// Filter the player's own T5 artwork at first use. No changes to fastfiles,
// font metrics, shared texture tables or the game's on-disk images.
#pragma push_macro("f32")
#undef f32
#include <d3dx9.h>
#pragma pop_macro("f32")
#include <vector>
#include "bo1_badge_aa.h"
namespace bo1pad {
struct Filtered {
    Icon icon;
    IDirect3DTexture9 *source{};
    RECT section{};
    char asset[96]{};
    void clear() {
        if(icon.texture) icon.texture->Release();
        *this=Filtered{};
    }
};
static constexpr int chartCount = 18;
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
// Each game module owns its badges. Only the render thread creates textures.
static constexpr int seatCount=8;
static Material seatTickets[seatCount];
// IDs 709..712 are monochrome/tinted HUD masters. Several viewports can
// request different pixel sizes in a single batch. Never free a queued icon.
static constexpr const char *hudNames[] = {
    "specialty_2x_zombies", "specialty_instakill_zombies", "waypoint_revive", "death_headshot"
};
static constexpr int hudCount = sizeof(hudNames)/sizeof(*hudNames);
#include <win32/bo1_hud/revive.inc>
// Four size-specific textures plus a mipmapped master. Never evict a
// material referenced by a queued draw when a fifth size or locale arrives.
static constexpr int hudVariants=5;
static constexpr int artSlots=seatCount+hudArtCount*hudVariants;
static Filtered seatArt[artSlots];
static int hudSides[hudArtCount][hudVariants-1]{};
static Filtered nativeHud[80], nativeFonts[6];
static bool seatQueued[seatCount]{};
Material *seatTicket(Material *white,int index) {
    if (!white || unsigned(index)>=seatCount) return nullptr;
    if (!seatQueued[index]) {
        seatTickets[index]=*white;
        seatTickets[index].info.name="bo1_seat";
        seatQueued[index]=true;
    }
    return &seatTickets[index];
}
static constexpr int badgeSource=256;
// Keep the source mip chain as a fallback for devices that cannot create
// or lock a non-power-of-two texture. No device readback or frame passes.
static IDirect3DTexture9 *bakeBadge(IDirect3DTexture9 *base,int side,int &changed) {
    BadgeAA::Pass pass;
    if(side<2 || side>badgeSource || !pass.prepare(side)) return nullptr;
    IDirect3DTexture9 *target=nullptr;
    if(FAILED(dx.device->CreateTexture(side,side,1,0,D3DFMT_A8R8G8B8,
            D3DPOOL_MANAGED,&target,nullptr)) || !target) return nullptr;
    D3DLOCKED_RECT src{},dst{};
    bool ok=false;
    if(SUCCEEDED(base->LockRect(0,&src,nullptr,D3DLOCK_READONLY))) {
        if(SUCCEEDED(target->LockRect(0,&dst,nullptr,0))) {
            changed=pass.apply(static_cast<const BadgeAA::Pixel*>(src.pBits),src.Pitch,
                          badgeSource,static_cast<BadgeAA::Pixel*>(dst.pBits),dst.Pitch);
            ok=SUCCEEDED(target->UnlockRect(0)) && changed>=0;
        }
        if(FAILED(base->UnlockRect(0))) ok=false;
    }
    if(!ok) {target->Release();return nullptr;}
    return target;
}
static const Material *readSeat(int index,int pixels) {
    static int seatPixels[artSlots]{};
    const int resource = index < seatCount ? index : seatCount + (index-seatCount)/hudVariants;
    if(seatPixels[index]!=pixels) {
        seatArt[index].clear();
        seatPixels[index]=pixels;
    }
    auto &i=seatArt[index].icon;
    if (i.texture) return &i.material;
    auto *white=rgp.whiteMaterial;
    if (!dx.device || i.failed || !white || white->textureCount!=1 ||
        !white->textureTable || !white->textureTable[0].u.image) return nullptr;
    i.failed=true;
    HMODULE module=nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&seatArt[0]),&module)) return nullptr;
    int side=badgeSource, levels=6;
    if (FAILED(D3DXCreateTextureFromResourceExW(dx.device,module,MAKEINTRESOURCEW(701+resource),
              side,side,levels,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,D3DX_FILTER_NONE,D3DX_FILTER_BOX,
              0,nullptr,nullptr,&i.texture)) || !i.texture) {
        if (getenv("BO1_N4_QA")) BO1_Trace("FAIL player badge");
        return nullptr;
    }
    int changed=0;
    if(auto *tex=bakeBadge(i.texture,pixels,changed)) {
        i.texture->Release();
        i.texture=tex;
        side=pixels;
        levels=1;
    }
    if(getenv("BO1_N4_QA")) {
        char report[128];
        snprintf(report,sizeof report,"badge seat=%d target=%d texture=%d levels=%d blended=%d",
                 index+1,pixels,side,levels,changed);
        BO1_Trace(report);
    }
    i.material=*white;
    i.table=white->textureTable[0];
    i.image=*i.table.u.image;
    i.material.info.name=resource<seatCount ? "bo1_seat" : hudNames[resource-seatCount<hudCount ? resource-seatCount : 2];
    i.image.name=bo1PromptImage;
    i.image.width=i.image.height=static_cast<unsigned short>(side);
    i.image.levelCount=static_cast<unsigned char>(levels);
    i.image.streaming=0;
    i.image.pixels=nullptr;
    i.image.texture.map=i.texture;
    i.table.samplerState=0x72;
    i.table.u.image=&i.image;
    i.material.textureTable=&i.table;
    i.failed=false;
    return &i.material;
}
#ifdef KISAK_SP
#include "bo1_title.inl"
#endif
static void clearHD() {
#ifdef KISAK_SP
    clearTitle();
#endif
    for(int n=0;n<seatCount;n++){
        seatArt[n].clear();
        seatQueued[n]=false;
    }
    for (int n=seatCount;n<artSlots;++n) seatArt[n].clear();
    std::memset(hudSides,0,sizeof hudSides);
    for (auto &entry:nativeHud) entry.clear();
    for (auto &entry:nativeFonts) entry.clear();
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
static void resample(const Pixel *src,int w,int h,Pixel *out,int dim,int height,int face) {
    // The vertical filter touches at most four consecutive source rows.
    // Clamping may repeat a tap but cannot map distinct live rows to the
    // same slot. The keys live for this resample call only.
    const int cachedRows=(std::min)(h,4);
    std::vector<Linear> row(dim*cachedRows);
    std::vector<Coeff> horizontal(h>=6?dim:0);
    for(int x=0;x<int(horizontal.size());++x) kernel(horizontal[x],x,w,dim);
    int loaded[4]={-1,-1,-1,-1};
    const float radius=dim*(20.f/42.f);
    for(int y=0;y<height;++y) {
        Coeff c;kernel(c,y,h,height);
        const Linear *taps[4];
        for(int k=0;k<4;++k) {
            const int sy=c.i[k],slot=sy&3;
            auto *line=row.data()+slot*dim;
            taps[k]=line;
            if(loaded[slot]==sy) continue;
            const auto *input=src+sy*w;
            for(int x=0;x<dim;++x) {
                // Avoid allocating more than a full intermediate for tiny glyphs.
                Coeff local;
                if(horizontal.empty()) kernel(local,x,w,dim);
                const Coeff &cx=horizontal.empty()?local:horizontal[x];
                Linear p{};
                for(int i=0;i<4;++i) {
                    auto s=input[cx.i[i]];
                    float a=cx.t[i]*s.a;
                    p.b+=a*s.b;p.g+=a*s.g;p.r+=a*s.r;p.a+=a;
                }
                line[x]=p;
            }
            loaded[slot]=sy;
        }
        for(int x=0;x<dim;++x) {
            Linear p{};
            for(int i=0;i<4;++i) {
                auto s=taps[i][x];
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
static void halfSize(Pixel *src,int side,int height) {
    for(int y=0;y<height;y+=2) for(int x=0;x<side;x+=2) {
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
static Material *filtered(Filtered &entry,IDirect3DTexture9 *source,RECT sub,int side,int face) try {
    if(!source || !dx.device || !rgp.whiteMaterial || !rgp.whiteMaterial->textureTable ||
       !rgp.whiteMaterial->textureTable[0].u.image) return nullptr;
    auto &i=entry.icon;
    if(source==entry.source && EqualRect(&sub,&entry.section)) return i.texture ? &i.material : nullptr;
    // Different commands in a queued batch may still reference the first
    // atlas. Alternate fonts use their native fallback until the next reset.
    if(i.texture) return nullptr;
    const int w=sub.right-sub.left,h=sub.bottom-sub.top;
    if(w<2 || h<2 || w>1024 || h>1024 || sub.left<0 || sub.top<0) return nullptr;
    const int height=face<=-100 ? h*2 : side;
    entry.source=source;entry.section=sub;
    D3DSURFACE_DESC desc{};
    if(FAILED(source->GetLevelDesc(0,&desc)) || unsigned(sub.right)>desc.Width || unsigned(sub.bottom)>desc.Height) return nullptr;
    std::vector<Pixel> pixels(w*h);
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
    D3DLOCKED_RECT box{};
    hr=tmp->LockRect(&box,&sub,D3DLOCK_READONLY);
    if(SUCCEEDED(hr)) {
        for(int y=0;y<h;++y)
            memcpy(pixels.data()+y*w,static_cast<unsigned char*>(box.pBits)+box.Pitch*y,w*sizeof(Pixel));
        hr=tmp->UnlockRect();
    }
    tmp->Release();
    if(FAILED(hr)) return nullptr;
    std::vector<Pixel> out(side*height);
    resample(pixels.data(),w,h,out.data(),side,height,face);
    if (face == -100 && side == height && side <= 256) {
        // Reconstruct the original edge before integrating the destination
        // footprint. Mips are reduced in premultiplied alpha below.
        std::vector<BadgeAA::Pixel> corrected(side*side);
        if (BadgeAA::render(reinterpret_cast<const BadgeAA::Pixel*>(out.data()),side*4,side,
                            corrected.data(),side*4,side)>=0)
            std::memcpy(out.data(),corrected.data(),side*side*sizeof(Pixel));
    }
    unsigned levels=1;
    for(int x=side,y=height;x>8 && y>8 && !(x&1) && !(y&1);x/=2,y/=2)++levels;
    IDirect3DTexture9 *tex=nullptr;
    if(FAILED(dx.device->CreateTexture(side,height,levels,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&tex,nullptr))) return nullptr;
    for(unsigned l=0,n=side,rows=height;l<levels;++l,n/=2,rows/=2) {
        if(FAILED(tex->LockRect(l,&box,nullptr,0))) {tex->Release();return nullptr;}
        for(unsigned y=0;y<rows;++y)
            memcpy(static_cast<unsigned char*>(box.pBits)+box.Pitch*y,out.data()+y*n,n*sizeof(Pixel));
        if(face>=0)smoothCoverage(static_cast<unsigned char*>(box.pBits),box.Pitch,n);
        if(FAILED(tex->UnlockRect(l))) {tex->Release();return nullptr;}
        if(l+1<levels) halfSize(out.data(),n,rows);
    }
    i.texture=tex;
    i.material=*rgp.whiteMaterial;i.table=i.material.textureTable[0];i.image=*i.table.u.image;
    i.material.info.name="bo1_ui_filtered";i.image.name=face>=0?bo1PromptImage:"bo1_ui_filtered";
    i.image.streaming=0;i.image.pixels=nullptr;i.image.texture.map=tex;
    i.image.width=static_cast<unsigned short>(side);i.image.height=static_cast<unsigned short>(height);i.image.levelCount=static_cast<unsigned char>(levels);
    i.table.samplerState=0x72;i.table.u.image=&i.image;i.material.textureTable=&i.table;
    if(getenv("BO1_N4_QA")) {
        char report[150];snprintf(report,sizeof report,"HUD glyph=%d native=%dx%d filtered=%d mips=%u",face,w,h,side,levels);
        BO1_Trace(report);
    }
    return &i.material;
} catch(const std::bad_alloc &) {
    // No GPU references or locks span a scratch allocation. Keep the
    // source key so later draws use the original without retrying.
    return nullptr;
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
        L"DualSense.png",L"XboxDpad.png",L"DualSenseEdge.png",L"XboxOne.png",L"XboxSeries.png",L"DualShock4V2.png",
        L"SwitchPro.png",L"JoyCon.png",L"SwitchPro2.png",L"JoyCon2.png",L"WiiUPro.png",L"WiiUGamePad.png",L"SteamDeck.png",L"SteamController.png",L"SteamController2.png"};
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
// Keep the game's font metrics, UVs, colours and advance widths. Build a
// mipmapped copy of small native font pages, including the original shader.
static const Material *nativeArt(const Material *mat,bool font) {
    if (!mat || mat->textureCount!=1 || !mat->textureTable || mat->textureTable[0].semantic==11) return mat;
    auto *img=mat->textureTable[0].u.image;
    static const bool logPages=getenv("BO1_N4_QA")!=nullptr;
    if (logPages && font && img && img->name) {
        static const GfxImage *logged[12]{};
        for(auto &known:logged) {
            if(known==img)break;
            if(!known) {
                known=img;
                char report[140];
                snprintf(report,sizeof report,"HUD page %s %dx%d mapType=%d",img->name,img->width,img->height,int(img->mapType));
                BO1_Trace(report);
                break;
            }
        }
    }
    if (!img || !img->name || !img->texture.map || img->mapType!=3 ||
        img->width<8 || img->height<8 || img->width>(font ? 1024 : 128) ||
        img->height>(font ? 1024 : 128) || (font && img->width*img->height>524288)) return mat;
    const char *name=img->name;
    if (!font && strncmp(name,"compassping_",12) && strncmp(name,"specialty_",10) &&
        strncmp(name,"hud_",4) && strncmp(name,"rank_",5) && strncmp(name,"waypoint_",9) &&
        strncmp(name,"death_",6) && strncmp(name,"killicon_",9) && strncmp(name,"minimap_icon_",13)) return mat;
    auto *entries=font ? nativeFonts : nativeHud;
    const int count=font ? 6 : 80;
    const int side=img->width;
    for(int k=0;k<count;++k) {
        auto &entry=entries[k];
        if(entry.source && (entry.source!=img->texture.map || strcmp(entry.asset,name))) continue;
        if(entry.source) return entry.icon.texture ? &entry.icon.material : mat;
        D3DSURFACE_DESC desc{};
        if(FAILED(img->texture.map->GetLevelDesc(0,&desc)) || desc.Pool!=D3DPOOL_MANAGED ||
            desc.Width!=side || desc.Height!=img->height) return mat;
        RECT rect{0,0,side,img->height};
        if(strlen(name)>=sizeof entry.asset)return mat;
        strcpy_s(entry.asset,name);
        auto *result=filtered(entry,img->texture.map,rect,side*2,font ? -101 : -100);
        if(!result)return mat;
        auto &icon=entry.icon;
        icon.material=*mat;
        icon.material.info.name=font ? "bo1_native_font" : "bo1_native_hud";
        icon.table=mat->textureTable[0];
        icon.table.samplerState=0x72;
        icon.table.u.image=&icon.image;
        icon.material.textureTable=&icon.table;
        if(getenv("BO1_N4_QA")) {
            char report[168];
            snprintf(report,sizeof report,"HUD art %s %s %dx%d -> %dx%d",font?"font":"icon",name,side,img->height,side*2,img->height*2);
            BO1_Trace(report);
        }
        return result;
    }
    return mat;
}
// Use the actual UI language at draw time. A waypoint may arrive via the
// 3D pass, a 2D HUD command or an inline icon, even while its IWD streams.
static bool isRevive(const Material *mat) {
    if(!mat)return false;
    if(mat->info.name && !_stricmp(mat->info.name,hudNames[2]))return true;
    if(mat->textureCount!=1 || !mat->textureTable || mat->textureTable->semantic==11)return false;
    const auto *img=mat->textureTable->u.image;
    return img && img->name && !_stricmp(img->name,hudNames[2]);
}
static int reviveArt() {
    return localizedRevive(LocalLanguage::current(LocalLanguage::Game));
}
// Preserve the original world shader, depth state and projection. Never
// modify the streamed source material or borrow a 2D material's technique.
const Material *worldWaypoint(const Material *mat) {
    if(!isRevive(mat) || mat->textureCount!=1 || !mat->textureTable || mat->textureTable->semantic==11)return mat;
    const int art=reviveArt();
    if(art<0 || art>=hudArtCount)return mat;
    const auto *master=readSeat(seatCount+art*hudVariants+hudVariants-1,0);
    if(!master)return mat;
    struct WorldIcon { Material material; MaterialTextureDef table; };
    static WorldIcon icons[hudArtCount]{};
    auto &icon=icons[art];
    icon.material=*mat;
    icon.table=*mat->textureTable;
    icon.table.u.image=master->textureTable->u.image;
    icon.material.textureTable=&icon.table;
    return &icon.material;
}
static const Material *sizedHud(const Material *mat,int n,float &x,float &y,float &w,float &h) {
    if (!(w>=2.f && h>=2.f && w<4096.f && h<4096.f)) return mat;
    const int side=(std::min)(256,int(floorf((std::max)(w,h)+.5f)));
    const int art=n==2 ? reviveArt() : n;
    if(art<0 || art>=hudArtCount)return mat;
    int slot=0;
    for (;slot<hudVariants-1;++slot) {
        int &size=hudSides[art][slot];
        if(size && size!=side)continue;
        if(!size && getenv("BO1_N4_QA")) {
            char report[128];
            snprintf(report,sizeof report,"HUD master %s size=%d resource=%d",hudNames[n],side,709+art);
            BO1_Trace(report);
        }
        size=side;
        break;
    }
    const int first=seatCount+art*hudVariants;
    const auto *result=slot<hudVariants-1 ? readSeat(first+slot,side) : nullptr;
    if(!result) result=readSeat(first+hudVariants-1,0);
    if(!result)return mat;
    x=floorf(x+.5f); y=floorf(y+.5f);
    w=floorf(w+.5f); h=floorf(h+.5f);
    return result;
}
static const Material *hudHD(const Material *mat,float &x,float &y,float &w,float &h) {
    if(isRevive(mat))return sizedHud(mat,2,x,y,w,h);
    if (!mat || mat->textureCount!=1 || !mat->textureTable || mat->textureTable[0].semantic==11) return mat;
    const auto *image=mat->textureTable[0].u.image;
    if (!image || !image->name || image->mapType!=3) return mat;
    for(int n=0;n<hudCount;++n) {
        if (strcmp(image->name,hudNames[n]) && (!mat->info.name || strcmp(mat->info.name,hudNames[n]))) continue;
        return sizedHud(mat,n,x,y,w,h);
    }
    return nativeArt(mat,false);
}
static const Material *chartHD(const Material *mat,float &x,float &y,float &w,float &h) {
#ifdef KISAK_SP
    if(mat && mat->info.name && mat->info.name[0]=='b')
        for(int id=0;id<titleCount;++id)if(mat==&titleTickets[id]) {
            x=floorf(x+.5f); y=floorf(y+.5f);
            w=floorf(w+.5f); h=floorf(h+.5f);
            auto *result=titleTexture(id,int(w),int(h));
            if(!result)InterlockedExchange(&titleUnavailable,1);
            return result;
        }
#endif
    if (mat && mat->info.name && mat->info.name[0]=='b')
        for (int n=0;n<seatCount;++n) if(mat==&seatTickets[n]) {
            const int side=BadgeAA::align(x,y,w,h);
            return side ? readSeat(n,side) : nullptr;
        }
    if(mat==dpads || mat==dpads+1) {
        auto *icon=mat==dpads ? readChart(4) : getIcon(24+101);
        return icon ? icon : mat;
    }
    if(mat && mat->info.name && mat->info.name[0]=='b')
        for(int n=0;n<chartCount;n++)if(mat==&chartTickets[n]) return readChart(n);
    if(!mat || mat->textureCount!=1 || !mat->textureTable || mat->textureTable[0].semantic==11) return mat;
    auto *img=mat->textureTable[0].u.image;
    if(!img || !img->name || !img->texture.map || img->width>512)
        return isRevive(mat)?sizedHud(mat,2,x,y,w,h):mat;
    if(img->width!=img->height)return hudHD(mat,x,y,w,h);
    auto name=img->name;
    if(*name!='x' && *name!='u' && *name!='h') return hudHD(mat,x,y,w,h);
    static constexpr const char *names[]={"xenon_controller_top","xenon_stick_move","xenon_stick_move_look",
        "xenon_stick_move_turn","xenon_stick_turn","ui_button_xenon_dpad_64x64","hud_dpad_xenon"};
    for(unsigned i=0;i<7;++i) if(!strcmp(name,names[i])) {
        RECT r{0,0,img->width,img->height};
        auto *result=filtered(diagrams[i],img->texture.map,r,img->width*2,-1-int(i));
        return result ? result : mat;
    }
    return hudHD(mat,x,y,w,h);
}
}

