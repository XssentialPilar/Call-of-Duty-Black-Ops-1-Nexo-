// Filter the player's own T5 artwork at first use. No changes to fastfiles,
// font metrics, shared texture tables or the game's on-disk images.
#pragma push_macro("f32")
#undef f32
#include <d3dx9.h>
#pragma pop_macro("f32")
#include <vector>
namespace bo1pad {
struct Filtered {
    Icon icon;
    IDirect3DTexture9 *source{};
    RECT section{};
    void clear() {
        if(icon.texture) icon.texture->Release();
        *this=Filtered{};
    }
};
static constexpr int chartCount = 9;
static Filtered buttonsHD[24], diagrams[7],chartArt[chartCount];
static Material dpads[2];
static bool dpadQueued[2]{};
Material *dpadTicket(Material *base,bool sony) {
    if(!dpadQueued[sony]) {
        dpads[sony]=*base;
        dpads[sony].info.name="bo1_dpad";
        dpadQueued[sony]=true;
    }
    return &dpads[sony];
}
static Material chartTickets[chartCount];
static bool chartQueued[chartCount];
// The game thread queues a model-specific ticket. Only the draw thread
// touches the D3D texture, independent of a subsequent input change.
Material *chartTicket(Material *white,int model) {
    if(!white || unsigned(model)>=chartCount || model==4)return nullptr;
    if(!chartQueued[model]){
        chartTickets[model]=*white;
        chartTickets[model].info.name="bo1_layout";
        chartQueued[model]=true;
    }
    return &chartTickets[model];
}
static void clearHD() {
    dpadQueued[0]=dpadQueued[1]=false;
    for(auto &item:buttonsHD)item.clear();
    for(auto &item:diagrams)item.clear();
    for(int n=0;n<chartCount;n++){
        chartArt[n].clear();chartQueued[n]=false;
    }
}
struct Pixel {unsigned char b,g,r,a;};
static inline unsigned char byteOf(float v){return static_cast<unsigned char>(v<=0?0:v>=255?255:int(v+.5f));}
static inline float clip(float x){return x<0?0:x>1?1:x;}
struct Coeff {int i[4];float t[4];};
static void kernel(Coeff &k, int x,int src,int dst) {
    const float f=(x+.5f)*src/dst-.5f;
    const int j=int(floorf(f));
    const float u=f-j, v=1-u;
    k.t[0]=-.5f*u*v*v;
    k.t[1]=1+u*u*(1.5f*u-2.5f);
    k.t[2]=1+v*v*(1.5f*v-2.5f);
    k.t[3]=-.5f*u*u*v;
    for(int z=0;z<4;z++) {int at=j-1+z;k.i[z]=at<0?0:at>=src?src-1:at;}
}
// Catmull-Rom in premultiplied alpha. A separable pass keeps the cost of
// the larger controller chart low. Edge pixels retain the source hue.
struct Linear { float b,g,r,a; };
static void resample(const Pixel *src,int w,int h,Pixel *out,int dim,int face) {
    std::vector<Linear> row(dim*h);
    for(int x=0;x<dim;++x) {
        Coeff c;kernel(c,x,w,dim);
        for(int y=0;y<h;++y) {
            Linear p{};
            for(int i=0;i<4;++i) {
                auto s=src[y*w+c.i[i]];
                float a=c.t[i]*s.a;
                p.b+=a*s.b;p.g+=a*s.g;p.r+=a*s.r;p.a+=a;
            }
            row[y*dim+x]=p;
        }
    }
    const float radius=dim*(20.f/42.f);
    for(int y=0;y<dim;++y) {
        Coeff c;kernel(c,y,h,dim);
        for(int x=0;x<dim;++x) {
            Linear p{};
            for(int i=0;i<4;++i) {
                auto s=row[c.i[i]*dim+x];
                float t=c.t[i];p.b+=s.b*t;p.g+=s.g*t;p.r+=s.r*t;p.a+=s.a*t;
            }
            float alpha=p.a;
            if(face>=1 && face<=4 && w==42 && h==42) {
                // Only the circular rim is analytical. Preserve each button's
                // lettering, pigment, relief and recessed shading from T5.
                float u=x+.5f-dim*.5f,v=y+.5f-dim*.5f;
                float d=sqrtf(u*u+v*v);
                if(d>radius-8) {
                    alpha=255*clip(radius+.5f-d);
                    if(alpha>0) {
                        const float t=p.a<180?1.f:clip((d-radius+8)*.28f);
                        const float inner=(radius-8)/d;
                        const float ix=(u*inner/dim+.5f)*w-.5f,iy=(v*inner/dim+.5f)*h-.5f;
                        const int sx=int(ix),sy=int(iy);
                        const float fx=ix-sx,fy=iy-sy;
                        const auto at=[&](unsigned char Pixel::*component){
                            const auto *s=src+sy*w+sx;
                            return (s[0].*component*(1-fx)+s[1].*component*fx)*(1-fy)
                                  +(s[w].*component*(1-fx)+s[w+1].*component*fx)*fy;
                        };
                        const float keep=p.a>.5f?(1-t)/p.a:0;
                        p={p.b*keep+at(&Pixel::b)*t,p.g*keep+at(&Pixel::g)*t,p.r*keep+at(&Pixel::r)*t,1.f};
                    }
                }
            }
            const float inv=p.a>.5f?1.f/p.a:0.f;
            float b=p.b*inv,g=p.g*inv,r=p.r*inv;
            if(face>=1 && face<=4) {
                const float white=(std::min)(b,(std::min)(r,g));
                float step=clip((white-60.f)/185.f);
                float boost=42.f*step*(1-step)*(2*step-1);
                b+=boost;g+=boost;r+=boost;
            }
            out[y*dim+x]={byteOf(b),byteOf(g),byteOf(r),byteOf(alpha)};
        }
    }
}
static void halfSize(Pixel *src,int side) {
    for(int y=0;y<side;y+=2) for(int x=0;x<side;x+=2) {
        auto p=src+y*side+x;
        const int a=p[0].a+p[1].a+p[side].a+p[side+1].a;
        auto channel=[&](unsigned char Pixel::*v)->unsigned char {
            if(!a) return 0;
            return static_cast<unsigned char>((p[0].*v*p[0].a+p[1].*v*p[1].a+
                p[side].*v*p[side].a+p[side+1].*v*p[side+1].a+a/2)/a);
        };
        src[(y/2)*(side/2)+x/2]={channel(&Pixel::b),channel(&Pixel::g),channel(&Pixel::r),
            static_cast<unsigned char>((a+2)/4)};
    }
}
static Material *filtered(Filtered &entry,IDirect3DTexture9 *source,RECT sub,int side,int face) {
    if(!source || !dx.device || !rgp.whiteMaterial || !rgp.whiteMaterial->textureTable ||
       !rgp.whiteMaterial->textureTable[0].u.image) return nullptr;
    auto &i=entry.icon;
    if(source==entry.source && EqualRect(&sub,&entry.section)) return i.texture ? &i.material : nullptr;
    // Different commands in a queued batch may still reference the first
    // atlas. Alternate fonts use their native fallback until the next reset.
    if(i.texture) return nullptr;
    const int w=sub.right-sub.left,h=sub.bottom-sub.top;
    if(w<2 || h<2 || w>512 || h>512 || sub.left<0 || sub.top<0) return nullptr;
    entry.source=source;entry.section=sub;
    D3DSURFACE_DESC desc{};
    if(FAILED(source->GetLevelDesc(0,&desc)) || unsigned(sub.right)>desc.Width || unsigned(sub.bottom)>desc.Height) return nullptr;
    IDirect3DSurface9 *s=nullptr,*tmp=nullptr;
    if(FAILED(source->GetSurfaceLevel(0,&s))) return nullptr;
    // Align the source for block-compressed surfaces. Only read the small
    // tile that is needed instead of downloading the entire font page.
    RECT crop{sub.left&~3L,sub.top&~3L,(std::min)((sub.right+3)&~3L,LONG(desc.Width)),
              (std::min)((sub.bottom+3)&~3L,LONG(desc.Height))};
    HRESULT hr=dx.device->CreateOffscreenPlainSurface(crop.right-crop.left,crop.bottom-crop.top,
                  D3DFMT_A8R8G8B8,D3DPOOL_SYSTEMMEM,&tmp,nullptr);
    if(SUCCEEDED(hr)) hr=D3DXLoadSurfaceFromSurface(tmp,nullptr,nullptr,s,nullptr,&crop,D3DX_FILTER_NONE,0);
    OffsetRect(&sub,-crop.left,-crop.top);
    s->Release();
    if(FAILED(hr)) {if(tmp)tmp->Release();return nullptr;}
    std::vector<Pixel> pixels(w*h);
    D3DLOCKED_RECT box{};
    hr=tmp->LockRect(&box,&sub,D3DLOCK_READONLY);
    if(SUCCEEDED(hr)) {
        for(int y=0;y<h;++y)
            memcpy(pixels.data()+y*w,static_cast<unsigned char*>(box.pBits)+box.Pitch*y,w*sizeof(Pixel));
        tmp->UnlockRect();
    }
    tmp->Release();
    if(FAILED(hr)) return nullptr;
    std::vector<Pixel> out(side*side);
    resample(pixels.data(),w,h,out.data(),side,face);
    unsigned levels=1;for(int n=side;n>8;n/=2)++levels;
    IDirect3DTexture9 *tex=nullptr;
    if(FAILED(dx.device->CreateTexture(side,side,levels,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&tex,nullptr))) return nullptr;
    for(unsigned l=0,n=side;l<levels;++l,n/=2) {
        if(FAILED(tex->LockRect(l,&box,nullptr,0))) {tex->Release();return nullptr;}
        for(unsigned y=0;y<n;++y)
            memcpy(static_cast<unsigned char*>(box.pBits)+box.Pitch*y,out.data()+y*n,n*sizeof(Pixel));
        if(face>=0)smoothCoverage(static_cast<unsigned char*>(box.pBits),box.Pitch,n);
        if(FAILED(tex->UnlockRect(l))) {tex->Release();return nullptr;}
        if(l+1<levels) halfSize(out.data(),n);
    }
    i.texture=tex;
    i.material=*rgp.whiteMaterial;i.table=i.material.textureTable[0];i.image=*i.table.u.image;
    i.material.info.name="bo1_ui_filtered";i.image.name=face>=0?bo1PromptImage:"bo1_ui_filtered";
    i.image.streaming=0;i.image.pixels=nullptr;i.image.texture.map=tex;
    i.image.width=i.image.height=static_cast<unsigned short>(side);i.image.levelCount=static_cast<unsigned char>(levels);
    i.table.samplerState=0x72;i.table.u.image=&i.image;i.material.textureTable=&i.table;
    if(getenv("BO1_N4_QA")) {
        char report[150];snprintf(report,sizeof report,"HUD glyph=%d native=%dx%d filtered=%d mips=%u",face,w,h,side,levels);
        BO1_Trace(report);
    }
    return &i.material;
}
static bool padLetter(unsigned n) {return (n>=1 && n<=6) || (n>=14 && n<=23);}
static Material *glyphHD(Font_s *font,const Glyph *g,unsigned letter) {
    if(!padLetter(letter) || !g || g->letter!=letter || !font || !font->material ||
       !font->material->textureTable || font->material->textureCount!=1) return nullptr;
    // A raw game font key without a player tag is the native Xbox path.
    static constexpr int byLetter[]={-1,0,1,2,3,6,7,-1,-1,-1,-1,-1,-1,-1,5,4,10,11,8,9,12,13,14,15};
    if(auto *button=getIcon(xboxBase+byLetter[letter]))return button;
    auto *img=font->material->textureTable[0].u.image;
    if(!img || !img->width || !img->height) return nullptr;
    RECT r{long(g->s0*img->width),long(g->t0*img->height),long(g->s1*img->width),long(g->t1*img->height)};
    return filtered(buttonsHD[letter],img->texture.map,r,128,letter);
}
// All layouts are transparent front views. No colour key (the white
// shell is opaque). Use mipmaps for the smaller settings preview.
static const Material *readChart(int n) {
    auto &i=chartArt[n].icon;
    if(i.texture)return &i.material;
    if(!dx.device || i.failed)return nullptr;
    auto *white=rgp.whiteMaterial;
    if(!white || !white->textureTable || !white->textureTable[0].u.image)return nullptr;
    static const wchar_t *const files[]={L"Xbox360.png",L"DualShock3.png",L"DualShock4.png",
        L"DualSense.png",L"XboxDpad.png",L"DualSenseEdge.png",L"XboxOne.png",L"XboxSeries.png",L"DualShock4V2.png"};
    static_assert(sizeof(files)/sizeof(*files)==chartCount);
    wchar_t path[MAX_PATH]{};
    const auto len=GetModuleFileNameW(nullptr,path,MAX_PATH);
    auto *end=len && len<MAX_PATH?wcsrchr(path,L'\\'):nullptr;
    i.failed=true;
    if(!end || swprintf_s(end+1,MAX_PATH-(end+1-path),L"NexoBO1\\BO1-Pads\\%s",files[n])<=0)return nullptr;
    const int w=n==4?256:1024,h=n==4?256:512,levels=n==4?5:7;
    HRESULT hr=D3DXCreateTextureFromFileExW(dx.device,path,w,h,levels,0,D3DFMT_A8R8G8B8,
        D3DPOOL_MANAGED,D3DX_FILTER_TRIANGLE|D3DX_FILTER_DITHER,D3DX_FILTER_BOX,
        0,nullptr,nullptr,&i.texture);
    if(FAILED(hr) || !i.texture){
        if(getenv("BO1_N4_QA"))BO1_Trace("FAIL controller chart");
        return nullptr;
    }
    i.material=*white;i.table=white->textureTable[0];i.image=*i.table.u.image;
    i.material.info.name="bo1_pad_photo";i.image.name="bo1_pad_photo";
    if(n==4){
        i.image.name=bo1PromptImage;
        for(int m=0;m<levels;++m){
            D3DLOCKED_RECT locked{};
            if(FAILED(i.texture->LockRect(m,&locked,nullptr,0)))break;
            smoothCoverage(static_cast<unsigned char*>(locked.pBits),locked.Pitch,w>>m);
            if(FAILED(i.texture->UnlockRect(m))){i.texture->Release();i.texture=nullptr;return nullptr;}
        }
    }
    i.image.streaming=0;i.image.pixels=nullptr;i.image.texture.map=i.texture;
    i.image.width=static_cast<unsigned short>(w);i.image.height=static_cast<unsigned short>(h);
    i.image.levelCount=static_cast<unsigned char>(levels);
    i.table.samplerState=0x72;i.table.u.image=&i.image;i.material.textureTable=&i.table;
    i.failed=false;
    if(getenv("BO1_N4_QA"))BO1_Trace(n==4?"MW3 Xbox D-pad OK":"controller photo OK");
    return &i.material;
}
static const Material *chartHD(const Material *mat) {
    if(mat==dpads || mat==dpads+1) {
        auto *icon=mat==dpads ? readChart(4) : getIcon(24+101);
        return icon ? icon : mat;
    }
    if(mat && mat->info.name && mat->info.name[0]=='b')
        for(int n=0;n<chartCount;n++)if(mat==&chartTickets[n]) return readChart(n);
    if(!mat || mat->textureCount!=1 || !mat->textureTable || mat->textureTable[0].semantic==11) return mat;
    auto *img=mat->textureTable[0].u.image;
    if(!img || !img->name || !img->texture.map || img->width!=img->height || img->width>512) return mat;
    auto name=img->name;
    if(*name!='x' && *name!='u' && *name!='h') return mat;
    static constexpr const char *names[]={"xenon_controller_top","xenon_stick_move","xenon_stick_move_look",
        "xenon_stick_move_turn","xenon_stick_turn","ui_button_xenon_dpad_64x64","hud_dpad_xenon"};
    for(unsigned i=0;i<7;++i) if(!strcmp(name,names[i])) {
        RECT r{0,0,img->width,img->height};
        auto *result=filtered(diagrams[i],img->texture.map,r,img->width*2,-1-int(i));
        return result ? result : mat;
    }
    return mat;
}
}

