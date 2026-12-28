// Included by RB_Draw3D after the renderer and the common DX9 state guard.
#include "camera_qa.h"
#include "compiled.h"
namespace NexoMotion {
using NexoSmaa::drop;
using NexoSmaa::Image;
struct Snapshot {
    IDirect3DSurface9 *copy=nullptr;
    D3DLOCKED_RECT pixels{};
    ~Snapshot(){if(pixels.pBits)copy->UnlockRect();drop(copy);}
    bool read(IDirect3DSurface9 *src){
        D3DSURFACE_DESC desc{};
        return src && SUCCEEDED(src->GetDesc(&desc)) &&
          SUCCEEDED(dx.device->CreateOffscreenPlainSurface(desc.Width,desc.Height,desc.Format,D3DPOOL_SYSTEMMEM,&copy,nullptr)) &&
          SUCCEEDED(dx.device->GetRenderTargetData(src,copy)) && SUCCEEDED(copy->LockRect(&pixels,nullptr,D3DLOCK_READONLY));
    }
    DWORD *row(int y)const{return (DWORD*)((char*)pixels.pBits+y*pixels.Pitch);}
};
// Hidden diagnostics only. A submitted mesh can be behind a wall or fail
// its depth comparison. Count only the velocity changes across its own draw.
struct ProbeState { unsigned attempts,last; bool proved; };
static ProbeState objectResults[4][2];
struct ObjectProbe {
    IDirect3DSurface9 *rt;
    int slot,w,h;
    unsigned frame,remaining[2];
    bool sampled=false;
    Snapshot before;
    bool begin(bool rigid){
        if(sampled)return false;
        auto &p=objectResults[slot][rigid];
        if(p.proved || p.attempts>=12 || (p.attempts && frame-p.last<32))return false;
        // Rotate through visible candidates if the first is occluded.
        if(remaining[rigid]){--remaining[rigid];return false;}
        sampled=true;p.last=frame;++p.attempts;
        if(before.read(rt))return true;
        BO1_Trace("Motion object readback failed before draw");
        return false;
    }
    void end(bool rigid){
        Snapshot after;
        if(!after.read(rt)){BO1_Trace("Motion object readback failed after draw");return;}
        unsigned changed=0,invalid=0;
        for(int y=0;y<h;y++){
            const DWORD *a=before.row(y),*b=after.row(y);
            for(int x=0;x<w;x++){
                if(!validVelocity(a[x]) || !validVelocity(b[x]))++invalid;
                else if(changedVelocity(a[x],b[x]))++changed;
            }
        }
        objectResults[slot][rigid].proved=changed>0 && !invalid;
        BO1_Trace(va("Motion object GPU slot=%d type=%s frame=%u changed=%u invalid=%u",
                     slot,rigid?"rigid":"skin",frame,changed,invalid));
    }
};
}
#include "objects.inl"
namespace NexoMotion {
struct History {
    GfxViewParms camera;
    const void *world;
    Models *models;
    unsigned frame,time,scene;
    int w,h;
    bool valid;
};
static History views[4];
struct GPU {
    IDirect3DStateBlock9 *state;
    IDirect3DVertexShader9 *quad,*mesh;
    IDirect3DPixelShader9 *motion,*object,*horizontal,*vertical,*adjacent,*gather[3];
    Image color,vel,tx,ty,nmax,resolve;
    int w,h,k,tw,th;
    UINT count;
    D3DFORMAT format;
    unsigned lastUse,sourceW,sourceH;
    D3DMULTISAMPLE_TYPE samples;
    bool matches(int width,int height,int radius,const D3DSURFACE_DESC &desc)const{
        return w==width && h==height && k==radius && format==desc.Format &&
            samples==desc.MultiSampleType && sourceW==desc.Width && sourceH==desc.Height;
    }
    void clear(){
        color.clear();vel.clear();tx.clear();ty.clear();nmax.clear();resolve.clear();
        w=h=k=0;
    }
    void release(){
        clear();drop(state);drop(quad);drop(mesh);drop(motion);drop(object);
        drop(horizontal);drop(vertical);drop(adjacent);
        for(auto &p:gather)drop(p);
    }
    bool start(){
        if(state)return true;
        auto *d=dx.device;
        D3DCAPS9 caps{};
        using namespace shaders;
        if(FAILED(d->GetDeviceCaps(&caps)) || caps.VertexShaderVersion<D3DVS_VERSION(3,0) ||
           caps.PixelShaderVersion<D3DPS_VERSION(3,0))return false;
        count=caps.NumSimultaneousRTs<4?caps.NumSimultaneousRTs:4;
        return SUCCEEDED(d->CreateVertexShader(fullscreen,&quad)) &&
            SUCCEEDED(d->CreateVertexShader(pose,&mesh)) &&
            SUCCEEDED(d->CreatePixelShader(velocity,&motion)) &&
            SUCCEEDED(d->CreatePixelShader(objectVelocity,&object)) &&
            SUCCEEDED(d->CreatePixelShader(tileX,&horizontal)) &&
            SUCCEEDED(d->CreatePixelShader(tileY,&vertical)) &&
            SUCCEEDED(d->CreatePixelShader(neighbor,&adjacent)) &&
            SUCCEEDED(d->CreatePixelShader(reconstruct8,&gather[0])) &&
            SUCCEEDED(d->CreatePixelShader(reconstruct16,&gather[1])) &&
            SUCCEEDED(d->CreatePixelShader(reconstruct24,&gather[2])) &&
            SUCCEEDED(d->CreateStateBlock(D3DSBT_ALL,&state));
    }
    bool prepare(int width,int height,int radius,const D3DSURFACE_DESC &desc){
        if(!start())return false;
        if(matches(width,height,radius,desc))return true;
        if(N4_BackgroundTest() && std::getenv("NEXO_QA_GRAPHICS"))
            BO1_Trace(va("Motion targets %dx%d K=%d MSAA=%u",width,height,radius,desc.MultiSampleType));
        samples=desc.MultiSampleType;sourceW=desc.Width;sourceH=desc.Height;
        clear();w=width;h=height;k=radius;format=desc.Format;
        tw=(w+k-1)/k;th=(h+k-1)/k;
        const auto vf=D3DFMT_G16R16F;
        return color.create(w,h,format) && vel.create(w,h,vf) && tx.create(tw,h,vf) &&
            ty.create(tw,th,vf) && nmax.create(tw,th,vf) &&
            (desc.MultiSampleType==D3DMULTISAMPLE_NONE || (desc.Width==UINT(w)&&desc.Height==UINT(h)) ||
             resolve.create(desc.Width,desc.Height,format));
    }
    bool draw(IDirect3DSurface9 *dest,int width,int height,IDirect3DPixelShader9 *ps,
              IDirect3DTexture9 *source=nullptr,int x=0,int y=0){
        auto *d=dx.device;
        const D3DVIEWPORT9 viewport{DWORD(x),DWORD(y),DWORD(width),DWORD(height),0,1};
        struct Vertex {float x,y,z,u,v;};
        const float l=-1.f-1.f/width,t=1.f+1.f/height;
        const Vertex verts[]={{l,t,0,0,0},{l+2,t,0,1,0},{l,t-2,0,0,1},{l+2,t-2,0,1,1}};
        return SUCCEEDED(d->SetRenderTarget(0,dest)) && SUCCEEDED(d->SetViewport(&viewport)) &&
            SUCCEEDED(d->SetTexture(0,source)) && SUCCEEDED(d->SetFVF(D3DFVF_XYZ|D3DFVF_TEX1)) &&
            SUCCEEDED(d->SetVertexShader(quad)) && SUCCEEDED(d->SetPixelShader(ps)) &&
            SUCCEEDED(d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,verts,sizeof(Vertex)));
    }
    bool execute(const GfxBackEndData *data,const GfxViewInfo *view,IDirect3DSurface9 *target,
                 IDirect3DTexture9 *depth,const D3DSURFACE_DESC &desc,const float *c,int qualityIndex,Models *models,int slot){
        auto *d=dx.device;
        NexoSmaa::Guard guard;
        guard.state=state;guard.mrtCount=count;guard.textures=4;
        if(!guard.begin())return false;
        const auto &vp=view->cullViewInfo.sceneViewport;
        RECT area={vp.x,vp.y,vp.x+w,vp.y+h};
        auto *src=target;
        if(desc.MultiSampleType!=D3DMULTISAMPLE_NONE){
            if(FAILED(d->StretchRect(target,nullptr,resolve.rt?resolve.rt:color.rt,nullptr,D3DTEXF_NONE)))return false;
            src=resolve.rt;
        }
        if(src && FAILED(d->StretchRect(src,&area,color.rt,nullptr,D3DTEXF_NONE)))return false;
        for(int i=0;i<4;i++){
            if(FAILED(d->SetTexture(i,nullptr)) ||
               FAILED(d->SetSamplerState(i,D3DSAMP_ADDRESSU,D3DTADDRESS_CLAMP)) ||
               FAILED(d->SetSamplerState(i,D3DSAMP_ADDRESSV,D3DTADDRESS_CLAMP)) ||
               FAILED(d->SetSamplerState(i,D3DSAMP_SRGBTEXTURE,0)) ||
               FAILED(d->SetSamplerState(i,D3DSAMP_MINFILTER,D3DTEXF_POINT)) ||
               FAILED(d->SetSamplerState(i,D3DSAMP_MAGFILTER,D3DTEXF_POINT)) ||
               FAILED(d->SetSamplerState(i,D3DSAMP_MIPFILTER,D3DTEXF_NONE)))return false;
        }
        if(FAILED(d->SetPixelShaderConstantF(0,c,18)) || FAILED(d->SetTexture(3,depth)) ||
           !draw(vel.rt,w,h,motion))return false;
        if(models){
            if(FAILED(d->SetVertexShaderConstantF(0,c,18)) ||
               FAILED(d->SetFVF(D3DFVF_XYZ|D3DFVF_TEX1|D3DFVF_TEXCOORDSIZE3(0))) ||
               FAILED(d->SetVertexShader(mesh)) || FAILED(d->SetPixelShader(object)))return false;
            if(N4_BackgroundTest() && std::getenv("NEXO_QA_OBJECTS") && std::getenv("NEXO_QA_MOTION") &&
               (!std::getenv("NEXO_QA_ALL_CAMERAS") || (data->splitscreen && data->viewInfoCount>1))){
                const auto *results=objectResults[slot];
                ObjectProbe probe{vel.rt,slot,w,h,unsigned(data->frameCount),
                    {models->skins ? results[0].attempts%models->skins : 0,
                     models->rigids ? results[1].attempts%models->rigids : 0}};
                if(!models->apply(data,view,&probe))return false;
            }else if(!models->apply(data,view,nullptr))return false;
        }
        if(!draw(tx.rt,tw,h,horizontal,vel.tex) || !draw(ty.rt,tw,th,vertical,tx.tex) ||
           !draw(nmax.rt,tw,th,adjacent,ty.tex))return false;
        // Detach NeighborMax before sampling it. Keep the scene alpha for post FX.
        if(FAILED(d->SetRenderTarget(0,target)) || FAILED(d->SetTexture(1,vel.tex)) ||
           FAILED(d->SetTexture(2,nmax.tex)) || FAILED(d->SetRenderState(D3DRS_COLORWRITEENABLE,7)) ||
           FAILED(d->SetSamplerState(0,D3DSAMP_MINFILTER,D3DTEXF_LINEAR)) ||
           FAILED(d->SetSamplerState(0,D3DSAMP_MAGFILTER,D3DTEXF_LINEAR)) ||
           !draw(target,w,h,gather[qualityIndex],color.tex,vp.x,vp.y))return false;
        return guard.restore();
    }
};
// Sequential views can reuse scratch surfaces, but a wide view over two
// half-width guests must not destroy and rebuild both sizes every frame.
static GPU pool[4];
static GPU &scratch(unsigned frame,int w,int h,int radius,const D3DSURFACE_DESC &desc){
    GPU *match=nullptr, *victim=pool;
    for(auto &g:pool){
        if(g.w && frame-g.lastUse>2u)g.clear();
        if(g.matches(w,h,radius,desc))match=&g;
        if(!g.w || (victim->w && frame-g.lastUse>frame-victim->lastUse))victim=&g;
    }
    GPU &out=match?*match:*victim;
    out.lastUse=frame;
    return out;
}
static bool suspended;
static unsigned lastError;
void shutdown(){
    for(auto &g:pool)g.release();
    for(auto &v:views){delete v.models;v.models=nullptr;v.valid=false;}
    for(auto &pair:objectResults)for(auto &p:pair)p={};
    suspended=false;
}
static bool active(const GfxViewInfo *view,const GfxBackEndData *data){
    const auto &s=submitted[bank(data)];
    if(!s.o.mode)return false;
    return s.frame==unsigned(data->frameCount) && unsigned(view-data->viewInfo)<4 &&
           dx.device && rgp.world && !view->isMissileCamera && !rg.renderHiResShot &&
           !r_reflectionProbeGenerate->current.enabled && view->sceneComposition.mainSceneMSAA==R_RENDERTARGET_SCENE &&
           (!suspended || s.frame-lastError>=180);
}
static void fail(const char *why){
    if(!suspended)BO1_Trace(va("Motion bypass: %s",why));
    for(auto &g:pool)g.release();
    for(auto &v:views)v.valid=false;
    suspended=true;
}
// QA only. Compare actual GPU color, alpha and velocity on a warm frame.
static void inspect(const GPU &gpu,int slot,const GfxViewport &vp,IDirect3DSurface9 *dst,IDirect3DSurface9 *depth){
    Snapshot pre,post,velocity,raw;
    if(gpu.format==D3DFMT_A16B16G16R16F||!pre.read(gpu.color.rt)||!post.read(dst)||!velocity.read(gpu.vel.rt))return;
    const bool hasDepth=raw.read(depth);
    int motion=0,changed=0,alpha=0,invalid=0;
    float zMin=1e30f,zMax=0;
    for(int y=0;y<vp.height;y++)for(int x=0;x<vp.width;x++){
        DWORD diff=pre.row(y)[x]^post.row(vp.y+y)[x+vp.x];
        changed+=(diff&0xffffff)!=0;
        alpha+=diff>>24!=0;
        DWORD v=velocity.row(y)[x];
        motion+=(v&0x7fff7fff)!=0;
        invalid+=!validVelocity(v);
        if(hasDepth){
            float z;memcpy(&z,&raw.row(vp.y+y)[vp.x+x],sizeof(float));
            if(z<zMin)zMin=z;
            if(z>zMax)zMax=z;
        }
    }
    BO1_Trace(va("Motion GPU slot=%d vectors=%d changed=%d alpha=%d invalid=%d floatz=%g..%g",
        slot,motion,changed,alpha,invalid,hasDepth?zMin:0.f,zMax));
}
static void run(GfxViewInfo *view,const GfxBackEndData *data,const NexoSmaa::Pass &smaa){
    const unsigned i=unsigned(view-data->viewInfo);
    const auto &s=submitted[bank(data)];
    const int slot=NexoSmaa::options[bank(data)].slotAt(s.frame,i);
    if(unsigned(slot)>=4 || !dx.device || !rgp.world)return;
    const auto &o=s.o;
    const auto &vp=view->cullViewInfo.sceneViewport;
    auto &h=views[slot];
    const auto &actual=view->cullViewInfo.viewParms;
    const auto &cur=smaa.restore?smaa.original:actual;
    const auto &p=cur.projectionMatrix.m;
    const auto &prev=h.camera;
    const unsigned now=unsigned(view->sceneDef.time),ms=now-h.time;
    float delta2=0,facing=0;
    for(int j=0;j<3;j++){
        float v=cur.origin[j]-prev.origin[j];
        delta2+=v*v;facing+=cur.axis[0][j]*prev.axis[0][j];
    }
    float matrix[4][4];
    bool ok=h.valid && h.w==vp.width && h.h==vp.height && p[0][0]>0 && p[1][1]>0 &&
        continuous(s.frame-h.frame,ms,view->playerTeleported!=0,h.world==rgp.world&&h.scene==s.scene[i],
                   delta2,o.cut,facing,prev.projectionMatrix.m[0][0]/p[0][0],prev.projectionMatrix.m[1][1]/p[1][1]) &&
        product(cur.inverseViewProjectionMatrix.m,prev.viewProjectionMatrix.m,matrix);
    float c[18][4]{};
    if(ok){
        memcpy(c[6],matrix,64);
        memcpy(c[10],cur.viewProjectionMatrix.m,64);
        memcpy(c[14],prev.viewProjectionMatrix.m,64);
    }
    h.valid=true;h.time=now;h.frame=s.frame;h.world=rgp.world;
    h.scene=s.scene[i];h.w=vp.width;h.h=vp.height;h.camera=cur;
    if(!ok){
        if(h.models)h.models->reset();
        return;
    }
    lastError=s.frame;
    auto *target=gfxRenderTargets[view->sceneComposition.mainSceneMSAA].surface.color;
    auto &zbuffer=gfxRenderTargets[R_RENDERTARGET_FLOAT_Z];
    auto *depth=zbuffer.image?zbuffer.image->texture.map:nullptr;
    D3DSURFACE_DESC desc{},z{};
    if(!target || !depth || FAILED(target->GetDesc(&desc)) || FAILED(depth->GetLevelDesc(0,&z)) ||
       vp.x<0 || vp.y<0 || h.w<2 || h.h<2 || UINT(vp.x+h.w)>desc.Width || UINT(vp.y+h.h)>desc.Height ||
       UINT(vp.x+h.w)>z.Width || UINT(vp.y+h.h)>z.Height)return fail("scene or FloatZ");
    bool hardware=z.Format==D3DFORMAT(MAKEFOURCC('I','N','T','Z'));
    bool hdr=desc.Format==D3DFMT_A16B16G16R16F;
    if((!hardware&&z.Format!=D3DFMT_R32F)||(!hdr && desc.Format!=D3DFMT_A8R8G8B8&&desc.Format!=D3DFMT_X8R8G8B8))
        return fail("color or depth format");
    int k=tile(o.radius,h.h);
    auto &gpu=scratch(s.frame,h.w,h.h,k,desc);
    if(!gpu.prepare(h.w,h.h,k,desc))return fail("SM3 or render targets");
    auto set=[&](int n,float a,float b,float u,float v){c[n][0]=a;c[n][1]=b;c[n][2]=u;c[n][3]=v;};
    set(0,1.f/h.w,1.f/h.h,float(h.w),float(h.h));
    set(1,float(k),exposure(o,float(ms)),o.weapon,hdr?0.f:1.f);
    set(2,1.f/gpu.tw,1.f/gpu.th,float(gpu.tw),float(gpu.th));
    set(3,float(h.w)/z.Width,float(h.h)/z.Height,float(vp.x)/z.Width,float(vp.y)/z.Height);
    set(4,p[2][2],p[3][2],cur.depthHackNearClip,hardware?1.f:0.f);
    set(5,float(s.frame%8)*5.588238f,o.nearLimit,actual.projectionMatrix.m[2][0]-p[2][0],actual.projectionMatrix.m[2][1]-p[2][1]);
    if(!o.objects && h.models){delete h.models;h.models=nullptr;}
    if(o.objects&&!h.models){
        h.models=new(std::nothrow) Models;
        if(h.models)h.models->reset();
    }
    if(unsigned(o.quality)>=3 || !gpu.execute(data,view,target,depth,desc,&c[0][0],o.quality,h.models,slot))
        return fail("DX9 copy, draw or restore");
    suspended=false;
    if(N4_BackgroundTest() && std::getenv("NEXO_QA_MOTION")){
        static unsigned samples[4]{};
        unsigned n=++samples[slot];
        static bool proved[4]{};
        const bool pan=data->splitscreen && data->viewInfoCount>1 && !proved[slot] && facing<.999995f &&
            (NexoCameraQA::panning.load(std::memory_order_relaxed)&(1u<<slot));
        if(n==1 || n==12 || n==90 || !(n%240) || pan){
            BO1_Trace(va("Motion rendered slot=%d n=%u %dx%d fmt=%d z=%d ms=%u q=%d k=%d rigid=%u skins=%u",
                slot,n,h.w,h.h,int(desc.Format),int(z.Format),ms,o.quality,k,
                h.models?h.models->rigids:0,h.models?h.models->skins:0));
            if(pan) { proved[slot]=true; BO1_Trace(va("QA camera pan slot=%d dot=%.7f",slot,facing)); }
            if(n==12 || n==90 || n==480 || pan)inspect(gpu,slot,vp,target,hardware?nullptr:zbuffer.surface.color);
        }
    }
}
}
