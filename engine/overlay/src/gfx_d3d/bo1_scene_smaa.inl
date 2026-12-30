// Included once by rb_draw3d.cpp. The whole pass lives on the render thread.
// DX9 has no Texture2DMS.Load. Rasterize the two spatial locations separately
// from the same immutable draw lists. Shadows, UI3D, queries, flares, secondary
// effects, HUD and fences still run once. Only the world color is replaced.
#include "smaa/AreaTex.h"
#include "smaa/SearchTex.h"
#include "smaa/compiled.h"
#include "smaa/view_policy.h"
#include "r_scene.h"
#include <initializer_list>
#include <universal/dvar.h>
#include "filmic/options.inl"

namespace NexoSmaa {
const dvar_s *mode, *sharp, *limit;
void registerOptions() {
    mode = _Dvar_RegisterInt("r_smaa",0,0,4,1u,"SMAA: Off, 1x, T2x, S2x, 4x");
    sharp = _Dvar_RegisterFloat("r_smaaSharpness",0.25f,0.f,1.f,1u,"Temporal SMAA sharpness");
    _Dvar_RegisterInt("ui_smaa",0,0,4,0u,"Pending anti-aliasing mode");
    _Dvar_RegisterFloat("ui_smaaSharpness",0.25f,0.f,1.f,0u,"Pending SMAA sharpness");
    limit = _Dvar_RegisterInt("r_smaaMax",4,0,4,0x40u,"Available SMAA quality");
}

static FrameOptions options[2];
void tag(const GfxBackEndData *data, int index, int slot, int subject) {
    if (unsigned(index)>=4) return;
    auto &settings=options[data==&s_backEndData[1]];
    if (!index)
        settings.begin(data->frameCount,mode && sharp ? mode->current.integer : 0,
                       sharp ? sharp->current.value : 0.f);
    settings.slots[index]=slot;
    settings.subjects[index]=subject;
}

template<class T> static void drop(T *&p) { if (p) { p->Release(); p=nullptr; } }
struct Image {
    IDirect3DTexture9 *tex;
    IDirect3DSurface9 *rt;
    void clear() { drop(rt); drop(tex); }
    bool create(int w,int h,D3DFORMAT fmt=D3DFMT_A8R8G8B8) {
        return SUCCEEDED(dx.device->CreateTexture(w,h,1,D3DUSAGE_RENDERTARGET,fmt,D3DPOOL_DEFAULT,&tex,nullptr))
            && SUCCEEDED(tex->GetSurfaceLevel(0,&rt));
    }
};
struct View {
    int w,h,x,y,quality;
    D3DFORMAT format;
    Image scene,edges,weights,first,filtered,history;
    GfxViewParms camera;
    HistoryStamp stamp;
    unsigned qaFrame,qaRun;
    int qaPair;
    void reset() {
        scene.clear(); edges.clear(); weights.clear(); first.clear(); filtered.clear(); history.clear();
        *this={};
    }
    bool prepare(const GfxViewport &vp,D3DFORMAT fmt,int q) {
        if (w==vp.width && h==vp.height && x==vp.x && y==vp.y && format==fmt && quality==q) return true;
        reset();
        w=vp.width; h=vp.height; x=vp.x; y=vp.y; format=fmt; quality=q;
        if (scene.create(w,h,fmt) && edges.create(w,h) && weights.create(w,h)
            && (q<3 || first.create(w,h)) && filtered.create(w,h)
            && ((q!=2 && q!=4) || history.create(w,h))) return true;
        reset(); return false;
    }
};
static View views[4];
static IDirect3DPixelShader9 *detect,*weights,*blend,*finish;
static IDirect3DTexture9 *area,*search;
static IDirect3DStateBlock9 *state;
static UINT mrtCount;
static volatile LONG unavailable;
static bool waitingForDevice;
void updateLimit() {
    NexoMotion::reload();
    // Dvars belong to the main thread, including after a device reset.
    if (!limit || !mode) return;
    const int maxMode=InterlockedCompareExchange(&unavailable,0,0)?0:4;
    if (limit->current.integer!=maxMode) Dvar_SetInt((dvar_s*)limit,maxMode);
}

static bool lookup(IDirect3DTexture9 *&dest,UINT w,UINT h,const unsigned char *src,bool pair) {
    auto *d=dx.device;
    IDirect3DTexture9 *upload=nullptr;
    if (FAILED(d->CreateTexture(w,h,1,0,D3DFMT_A8R8G8B8,D3DPOOL_DEFAULT,&dest,nullptr)) ||
        FAILED(d->CreateTexture(w,h,1,0,D3DFMT_A8R8G8B8,D3DPOOL_SYSTEMMEM,&upload,nullptr))) return false;
    D3DLOCKED_RECT lock{};
    bool ok=SUCCEEDED(upload->LockRect(0,&lock,nullptr,0));
    if (ok) {
        for (UINT y=0;y<h;++y) {
            auto *row=(DWORD*)((char*)lock.pBits+lock.Pitch*y);
            for (UINT x=0;x<w;++x) {
                DWORD red=*src++;
                DWORD alpha=pair ? *src++ : 255;
                row[x]=(alpha<<24)|(red<<16);
            }
        }
        ok=SUCCEEDED(upload->UnlockRect(0)) && SUCCEEDED(d->UpdateTexture(upload,dest));
    }
    drop(upload); return ok;
}
static void freeResources() {
    for (auto &v:views) v.reset();
    drop(state); drop(detect); drop(weights); drop(blend); drop(finish);
    drop(area); drop(search);
}
void shutdown() {
    freeResources(); waitingForDevice=false; InterlockedExchange(&unavailable,0);
}
static bool start() {
    if (state) return true;
    D3DCAPS9 caps{};
    auto *d=dx.device;
    if (FAILED(d->GetDeviceCaps(&caps)) || caps.PixelShaderVersion<D3DPS_VERSION(3,0)) return false;
    mrtCount=caps.NumSimultaneousRTs<4 ? caps.NumSimultaneousRTs : 4;
    return SUCCEEDED(d->CreatePixelShader(psDetect,&detect)) &&
        SUCCEEDED(d->CreatePixelShader(psWeights,&weights)) &&
        SUCCEEDED(d->CreatePixelShader(psBlend,&blend)) &&
        SUCCEEDED(d->CreatePixelShader(psFinish,&finish)) &&
        lookup(area,AREATEX_WIDTH,AREATEX_HEIGHT,areaTexBytes,true) &&
        lookup(search,SEARCHTEX_WIDTH,SEARCHTEX_HEIGHT,searchTexBytes,false) &&
        SUCCEEDED(d->CreateStateBlock(D3DSBT_ALL,&state));
}

// D3DSBT_ALL omits attachments. Save these explicitly, including the viewport
// and scissor reset by SetRenderTarget. Never leave a sampled RT bound.
struct Guard {
    IDirect3DStateBlock9 *state=NexoSmaa::state;
    UINT mrtCount=NexoSmaa::mrtCount;
    int textures=3;
    IDirect3DDevice9 *d=dx.device;
    IDirect3DSurface9 *colors[4]{}, *depth=nullptr;
    D3DVIEWPORT9 vp{};
    RECT clip{};
    bool active=false;
    // Bind the pass's actual vertex state once. Filmic restores the quad
    // state after mesh velocity draws; no binding survives this guard.
    bool begin(IDirect3DVertexShader9 *vs=nullptr,DWORD fvf=D3DFVF_XYZRHW|D3DFVF_TEX1) {
        if (FAILED(state->Capture()) || FAILED(d->GetRenderTarget(0,&colors[0])) ||
            FAILED(d->GetViewport(&vp)) || FAILED(d->GetScissorRect(&clip))) return false;
        for (UINT i=1;i<mrtCount;++i) {
            const HRESULT hr=d->GetRenderTarget(i,&colors[i]);
            if (FAILED(hr) && hr!=D3DERR_NOTFOUND) return false;
        }
        const HRESULT hr=d->GetDepthStencilSurface(&depth);
        if (FAILED(hr) && hr!=D3DERR_NOTFOUND) return false;
        active=true;
        if (depth && FAILED(d->SetDepthStencilSurface(nullptr))) return false;
        for (UINT i=1;i<mrtCount;++i)
            if (colors[i] && FAILED(d->SetRenderTarget(i,nullptr))) return false;
        if (FAILED(d->SetVertexShader(vs)) || FAILED(d->SetFVF(fvf)) ||
            FAILED(d->SetStreamSourceFreq(0,1))) return false;
        for (auto s:{D3DRS_ZENABLE,D3DRS_ZWRITEENABLE,D3DRS_ALPHATESTENABLE,D3DRS_ALPHABLENDENABLE,
                D3DRS_SEPARATEALPHABLENDENABLE,D3DRS_STENCILENABLE,D3DRS_SCISSORTESTENABLE,
                D3DRS_SRGBWRITEENABLE,D3DRS_FOGENABLE,D3DRS_CLIPPLANEENABLE,D3DRS_DITHERENABLE})
            if (FAILED(d->SetRenderState(s,0))) return false;
        if (FAILED(d->SetRenderState(D3DRS_MULTISAMPLEMASK,0xffffffff)) ||
            FAILED(d->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE)) ||
            FAILED(d->SetRenderState(D3DRS_FILLMODE,D3DFILL_SOLID)) ||
            FAILED(d->SetRenderState(D3DRS_COLORWRITEENABLE,15))) return false;
        return true;
    }
    // SMAA takes three linear samplers. Motion sets four point samplers,
    // never sampling the intermediate linear state of the old shared setup.
    bool samplers(D3DTEXTUREFILTERTYPE filter,bool detach) {
        for (int i=0;i<textures;++i) {
            if ((detach && FAILED(d->SetTexture(i,nullptr))) ||
                FAILED(d->SetSamplerState(i,D3DSAMP_ADDRESSU,D3DTADDRESS_CLAMP)) ||
                FAILED(d->SetSamplerState(i,D3DSAMP_ADDRESSV,D3DTADDRESS_CLAMP)) ||
                FAILED(d->SetSamplerState(i,D3DSAMP_SRGBTEXTURE,0)) ||
                FAILED(d->SetSamplerState(i,D3DSAMP_MINFILTER,filter)) ||
                FAILED(d->SetSamplerState(i,D3DSAMP_MAGFILTER,filter)) ||
                FAILED(d->SetSamplerState(i,D3DSAMP_MIPFILTER,D3DTEXF_NONE))) return false;
        }
        return true;
    }
    bool restore() {
        if (!active) return true;
        active=false;
        // Attempt every restoration even if a previous call failed. Do not
        // publish this sample into history after a partial state restore.
        bool ok=true;
        // Motion samples INTZ at s3. Detach that sampler on failure paths
        // as well, before reattaching a potentially shared depth surface.
        for(int i=0;i<textures;++i) ok &= SUCCEEDED(d->SetTexture(i,nullptr));
        ok &= SUCCEEDED(d->SetRenderTarget(0,colors[0]));
        for (UINT i=1;i<mrtCount;++i)
            if(colors[i]) ok &= SUCCEEDED(d->SetRenderTarget(i,colors[i]));
        if (depth) ok &= SUCCEEDED(d->SetDepthStencilSurface(depth));
        ok &= SUCCEEDED(state->Apply());
        ok &= SUCCEEDED(d->SetViewport(&vp));
        ok &= SUCCEEDED(d->SetScissorRect(&clip));
        return ok;
    }
    ~Guard() {
        restore();
        for(auto &p:colors) drop(p);
        drop(depth);
    }
};

static bool draw(View &v,IDirect3DSurface9 *target,IDirect3DPixelShader9 *shader,
                 IDirect3DTexture9 *a,IDirect3DTexture9 *b=nullptr,IDirect3DTexture9 *c=nullptr) {
    auto *d=dx.device;
    const bool finalPass=shader==finish;
    const DWORD x=finalPass?v.x:0,y=finalPass?v.y:0;
    const D3DVIEWPORT9 vp={x,y,DWORD(v.w),DWORD(v.h),0,1};
    const float l=float(x)-0.5f,t=float(y)-0.5f,r=l+v.w,bt=t+v.h;
    struct Vertex { float x,y,z,w,u,v; };
    const Vertex quad[]={{l,t,0,1,0,0},{r,t,0,1,1,0},{l,bt,0,1,0,1},{r,bt,0,1,1,1}};
    if (FAILED(d->SetRenderTarget(0,target)) || FAILED(d->SetViewport(&vp))) return false;
    // Edge detection discards flat pixels. Stale edges must never survive.
    if (shader==detect && FAILED(d->Clear(0,nullptr,D3DCLEAR_TARGET,0,1.f,0))) return false;
    if (finalPass) d->SetRenderState(D3DRS_COLORWRITEENABLE,7);
    return SUCCEEDED(d->SetTexture(0,a)) && SUCCEEDED(d->SetTexture(1,b)) &&
        SUCCEEDED(d->SetTexture(2,c)) && SUCCEEDED(d->SetPixelShader(shader)) &&
        SUCCEEDED(d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,quad,sizeof(Vertex)));
}

struct Pattern { float x,y,idx[4]; };
// Upward Y. These are the sample locations and area atlas offsets from
// SMAA.hlsl. Use a separate rasterization for each location in an S2x pair.
static const Pattern patterns[]={
    {0,0,{0,0,0,0}}, {0.25f,-0.25f,{1,1,1,0}}, {-0.25f,0.25f,{2,2,2,0}},
    {0.375f,-0.125f,{5,3,1,3}}, {-0.125f,0.375f,{4,6,2,3}},
    {0.125f,-0.375f,{3,5,1,4}}, {-0.375f,0.125f,{6,4,2,4}}
};
// Compare the GPU's own results on one warm frame of the isolated QA run.
// Nothing leaves the device for ordinary gameplay.
static void verify(View &v,bool previous,unsigned frame,int slot,IDirect3DSurface9 *target,bool finalScene) {
    // Read back the spatial pair before the late pass reuses filtered.
    // Comparing first against a tone-mapped frame would give a false pass.
    if(v.qaFrame!=frame) {
        if (frame-v.qaFrame!=1u) v.qaRun=0;
        v.qaFrame=frame;
        ++v.qaRun;
    }
    if (v.qaRun!=7) return;
    struct Read {
        IDirect3DSurface9 *copy=nullptr;
        D3DLOCKED_RECT pixels{};
        ~Read() { if(pixels.pBits)copy->UnlockRect(); drop(copy); }
        bool open(IDirect3DSurface9 *src) {
            D3DSURFACE_DESC desc{};
            auto *d=dx.device;
            return src && SUCCEEDED(src->GetDesc(&desc)) &&
                (desc.Format==D3DFMT_A8R8G8B8 || desc.Format==D3DFMT_X8R8G8B8) &&
                SUCCEEDED(d->CreateOffscreenPlainSurface(desc.Width,desc.Height,desc.Format,D3DPOOL_SYSTEMMEM,&copy,nullptr)) &&
                SUCCEEDED(d->GetRenderTargetData(src,copy)) && SUCCEEDED(copy->LockRect(&pixels,nullptr,D3DLOCK_READONLY));
        }
        const DWORD *row(int y) const { return (DWORD*)((char*)pixels.pBits+pixels.Pitch*y); }
    };
    auto count=[&](IDirect3DSurface9 *src,IDirect3DSurface9 *other=nullptr,int x0=0,int y0=0) {
        Read a,b;
        if (!a.open(src) || (other && !b.open(other))) return -1;
        int n=0;
        for (int y=0;y<v.h;++y) {
            auto lhs=a.row(y);
            auto rhs=other?b.row(y+y0)+x0:nullptr;
            for (int x=0;x<v.w;++x) if(rhs ? ((lhs[x]^rhs[x])&0xffffff) : lhs[x]) ++n;
        }
        return n;
    };
    if(!finalScene){
        v.qaPair=count(v.first.rt,v.filtered.rt);
        return;
    }
    int edges=count(v.edges.rt),weights=count(v.weights.rt);
    int different=v.qaPair;
    int changed=count(v.scene.rt,target,v.x,v.y);
    BO1_Trace(va("SMAA GPU test slot=%d q=%d size=%dx%d frame=%u edges=%d weights=%d history=%d pair=%d output=%d",
                 slot,v.quality,v.w,v.h,frame,edges,weights,int(previous),different,changed));
}

struct Pass {
    GfxViewInfo *info;
    GfxViewParms original;
    View *v=nullptr;
    IDirect3DSurface9 *target=nullptr;
    D3DSURFACE_DESC desc{};
    unsigned frame=0;
    int index=0, count=1, q=0, subject=0;
    float sharpness=0;
    bool restore=false;
    void fail(const char *why) {
        // The engine handles lost devices in RB_Present. Do not demote the
        // user's mode for a temporary loss, or create more default-pool
        // resources before recovery. Guard has already left scope here.
        const HRESULT device=dx.device->TestCooperativeLevel();
        waitingForDevice=device==D3DERR_DEVICELOST || device==D3DERR_DEVICENOTRESET;
        if (waitingForDevice) BO1_Trace("SMAA suspended during device loss");
        else {
            BO1_Trace(va("SMAA disabled for mode %d (%s)",q,why));
            InterlockedExchange(&unavailable,1);
        }
        if (restore) { info->cullViewInfo.viewParms=original; restore=false; }
        v=nullptr; count=1;
        freeResources();
    }
    Pass(GfxViewInfo *view,const GfxBackEndData *data):info(view) {
        if (!dx.device || view->isMissileCamera || rg.renderHiResShot ||
            r_reflectionProbeGenerate->current.enabled || view->sceneComposition.mainSceneMSAA!=R_RENDERTARGET_SCENE) return;
        if (waitingForDevice) {
            if (dx.device->TestCooperativeLevel()!=D3D_OK) return;
            waitingForDevice=false;
        }
        const unsigned i=unsigned(view-data->viewInfo);
        const auto &settings=options[data==&s_backEndData[1]];
        frame=data->frameCount;
        const int slot=settings.slotAt(frame,i);
        if (unsigned(slot)>=4) return;
        subject=settings.subjects[i];
        // Older profiles could enable both filters. Respect active MSAA
        // until the user applies the new single-choice graphics setting.
        q=settings.effective(dx.multiSampleType!=D3DMULTISAMPLE_NONE);
        sharpness=settings.sharpness;
        if (!q) {
            if(state) freeResources();
            if(N4_BackgroundTest() && std::getenv("NEXO_QA_MSAA")){
                static bool reported[4]{};
                auto *surface=gfxRenderTargets[R_RENDERTARGET_SCENE].surface.color;
                D3DSURFACE_DESC current{};
                if(!reported[slot] && data->splitscreen && surface && SUCCEEDED(surface->GetDesc(&current))){
                    const auto &r=info->cullViewInfo.sceneViewport;
                    BO1_Trace(va("Hardware AA slot=%d samples=%u view=%dx%d",slot,current.MultiSampleType,r.width,r.height));
                    reported[slot]=true;
                }
            }
            return;
        }
        if (InterlockedCompareExchange(&unavailable,0,0) || unsigned(q)>4) return;
        target=gfxRenderTargets[R_RENDERTARGET_SCENE].surface.color;
        const auto &vp=info->cullViewInfo.sceneViewport;
        if (!target || FAILED(target->GetDesc(&desc)) || vp.x<0 || vp.y<0 ||
            vp.width<2 || vp.height<2 || UINT(vp.x+vp.width)>desc.Width ||
            UINT(vp.y+vp.height)>desc.Height) return;
        // The actual surface is authoritative even when the presentation
        // parameters say NONE. Never resolve and then filter hardware MSAA.
        if (desc.MultiSampleType!=D3DMULTISAMPLE_NONE) {
            if (state) freeResources();
            return;
        }
        // Free incompatible targets for all seats before allocating any
        // replacement. The first submitted view can be a missile camera.
        for (auto &old:views)
            if (old.stamp.stale(frame,old.quality,q)) old.reset();
        if (!start()) { fail("shader model or lookup textures"); return; }
        auto &surface=views[slot];
        if (!surface.prepare(vp,desc.Format,q)) { fail("scene textures"); return; }
        original=info->cullViewInfo.viewParms;
        v=&surface;
        count=q>=3 ? 2:1;
        index=q==1?0 : q==2?(1+(frame&1)) : q==3?1:(3+2*(frame&1));
    }
    void offset(int sample) {
        if (!v || !index) return;
        const auto &p=patterns[index+sample];
        auto &m=info->cullViewInfo.viewParms;
        m=original; restore=true;
        m.projectionMatrix.m[2][0]+=2.f*p.x/v->w;
        m.projectionMatrix.m[2][1]+=2.f*p.y/v->h;
        R_SetupViewProjectionMatrices(&m,false);
    }
    // Reproject a ray, not a point at an invented depth. MatrixForViewer
    // uses right=-axis[1], up=axis[2] and forward=axis[0]. Work with both
    // clean projections: the two phase offsets must remain complementary.
    float reprojection(float (&rows)[3][4]) const {
        if (!v->history.tex || !v->stamp.reusable(frame,unsigned(info->sceneDef.time),
                rgp.world,subject,info->playerTeleported!=0)) return 0;
        const auto &old=v->camera;
        const float fx=original.projectionMatrix.m[0][0],fy=original.projectionMatrix.m[1][1];
        const float px=old.projectionMatrix.m[0][0],py=old.projectionMatrix.m[1][1];
        if (!(fx>0 && fy>0 && px>0 && py>0) || fabsf(px/fx-1.f)>.10f || fabsf(py/fy-1.f)>.10f) return 0;
        float distance=0,turn=0;
        for(int k=0;k<3;++k) {
            const float step=original.origin[k]-old.origin[k];
            distance+=step*step;
            const float dir=original.axis[0][k]-old.axis[0][k];
            turn+=dir*dir;
            const float u=-2.f*original.axis[1][k]/fx;
            const float vdir=-2.f*original.axis[2][k]/fy;
            const float ray[]={u,vdir,original.axis[0][k]-0.5f*(u+vdir)};
            for(int j=0;j<3;++j) {
                const float z=ray[j]*old.axis[0][k];
                rows[0][j]+=0.5f*(z-px*ray[j]*old.axis[1][k]);
                rows[1][j]+=0.5f*(z-py*ray[j]*old.axis[2][k]);
                rows[2][j]+=z;
            }
        }
        if (!(distance<1024.f && turn<0.04f)) return 0;
        return 1.f/(1.f+0.015f*distance+80.f*turn);
    }
    bool process(int sample,bool finalScene,float previous,const float (&rows)[3][4]) {
        Guard guard;
        if (!guard.begin() || !guard.samplers(D3DTEXF_LINEAR,false)) return false;
        auto *d=dx.device;
        if (desc.Width==UINT(v->w) && desc.Height==UINT(v->h)) {
            if (FAILED(d->StretchRect(target,nullptr,v->scene.rt,nullptr,D3DTEXF_NONE))) return false;
        } else {
            const RECT region={v->x,v->y,v->x+v->w,v->y+v->h};
            if (FAILED(d->StretchRect(target,&region,v->scene.rt,nullptr,D3DTEXF_NONE))) return false;
        }
        // The atlas coordinates and reprojection belong to this sample and
        // camera. c0..c5 are contiguous and consumed together by the first draw.
        const bool centered=finalScene && count==2;
        const auto &idx=patterns[centered?0:index+sample].idx;
        float constants[24]={
            1.f/v->w,1.f/v->h,float(v->w),float(v->h),
            idx[0],idx[1],idx[2],idx[3],
            previous,(finalScene && v->history.tex)?sharpness:0.f,float(sample),centered?1.f:0.f
        };
        memcpy(constants+12,rows,sizeof(rows));
        if (FAILED(d->SetPixelShaderConstantF(0,constants,6))) return false;
        if (!draw(*v,v->edges.rt,detect,v->scene.tex) ||
            !draw(*v,v->weights.rt,weights,v->edges.tex,area,search)) return false;
        bool last=finalScene || sample==count-1;
        if (!draw(*v,last?v->filtered.rt:v->first.rt,blend,v->scene.tex,v->weights.tex,
                  sample?v->first.tex:v->scene.tex)) return false;
        if (last && !draw(*v,target,finish,v->filtered.tex,previous?v->history.tex:v->filtered.tex)) return false;
        return guard.restore();
    }
    void complete(int sample,bool finalScene) {
        if (!v) return;
        float rows[3][4]{};
        const float previous=finalScene ? reprojection(rows) : 0.f;
        if (!process(sample,finalScene,previous,rows)) { fail("device operation"); return; }
        if ((finalScene || sample==1) && N4_BackgroundTest() && std::getenv("NEXO_QA_SCENE_AA"))
            verify(*v,previous>0,frame,int(v-views),target,finalScene);
        if(finalScene) {
            if (!v->stamp.valid) BO1_Trace(va("SMAA %d active: %dx%d, spatial=%d, temporal=%d",
                q,v->w,v->h,count,!!v->history.tex));
            if (v->history.tex) {
                v->camera=original;
                const auto swap=v->filtered;
                v->filtered=v->history;
                v->history=swap;
            }
            v->stamp={frame,unsigned(info->sceneDef.time),rgp.world,subject,true};
        }
    }
};
}
