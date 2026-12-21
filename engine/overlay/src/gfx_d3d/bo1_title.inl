// Included by bo1_sampling.inl in bo1pad. Only the backend owns GPU objects.
// Rasterize small snippets at 4x the *actual* output size, then average the
// mask in coverage space. White RGB at zero alpha avoids a dark fringe.
static constexpr int titleCount=3+FamilyCount;
static Material titleTickets[titleCount];
static bool titleQueued[titleCount];
static Filtered titleArt[3];
static volatile LONG titleUnavailable;
Material *titleTicket(Material *base,int id) {
    if(!base || id<0 || id>=titleCount || InterlockedCompareExchange(&titleUnavailable,0,0)) return nullptr;
    if(!titleQueued[id]) {
        titleTickets[id]=*base;
        titleTickets[id].info.name="bo1_title";
        titleQueued[id]=true;
    }
    return &titleTickets[id];
}
static void clearTitle() {
    for(auto &entry:titleArt)entry.clear();
    for(auto &flag:titleQueued)flag=false;
    InterlockedExchange(&titleUnavailable,0);
}
struct TitleMask {
    HDC dc=CreateCompatibleDC(nullptr);
    HFONT font{};
    HBITMAP bitmap{};
    void *bits{};
    int width{},height{};
    ~TitleMask() {
        if(dc) DeleteDC(dc);
        if(bitmap) DeleteObject(bitmap);
        if(font) DeleteObject(font);
    }
    bool draw(const wchar_t *text,int h) {
        if(!dc)return false;
        font=CreateFontW(-h*5,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
            OUT_TT_ONLY_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Arial");
        if(!font || !SelectObject(dc,font))return false;
        SIZE size{};
        int len=lstrlenW(text);
        if(!GetTextExtentPoint32W(dc,text,len,&size))return false;
        width=size.cx+8; height=size.cy+8;
        if(width<9 || width>16384 || height<9 || height>2048)return false;
        BITMAPINFO info{};
        auto &b=info.bmiHeader;
        b.biSize=sizeof b; b.biWidth=width; b.biHeight=-height;
        b.biPlanes=1; b.biBitCount=32; b.biCompression=BI_RGB;
        bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
        if(!bitmap || !bits || !SelectObject(dc,bitmap))return false;
        memset(bits,0,size_t(width)*height*4);
        SetTextColor(dc,RGB(255,255,255));SetBkMode(dc,TRANSPARENT);
        return TextOutW(dc,4,4,text,len) && GdiFlush();
    }
    unsigned sample(int x,int y) const {
        return static_cast<const unsigned *>(bits)[y*width+x]&255;
    }
};
static Material *titleTexture(int id,int w,int h) {
    if(id>=3)return getIcon(keyTile(Family(id-3),0));
    auto *white=rgp.whiteMaterial;
    if(!dx.device || !white || white->textureCount!=1 || !white->textureTable ||
       !white->textureTable->u.image || w<1 || h<1 || w>4096 || h>300)return nullptr;
    auto &entry=titleArt[id];
    auto &i=entry.icon;
    if(i.texture && i.image.width==w && i.image.height==h)return &i.material;
    static const wchar_t *const labels[]={L"Press Any Key",L"Press",L"button"};
    TitleMask mask;
    if(!mask.draw(labels[id],h))return nullptr;
    int l=mask.width,t=mask.height,r=0,b=0;
    for(int y=0;y<mask.height;++y) for(int x=0;x<mask.width;++x)if(mask.sample(x,y)) {
        if(x<l)l=x;
        if(y<t)t=y;
        if(x>=r)r=x+1;
        if(y>=b)b=y+1;
    }
    if(l>=r || t>=b)return nullptr;
    IDirect3DTexture9 *tex=nullptr;
    if(FAILED(dx.device->CreateTexture(w,h,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&tex,nullptr)))return nullptr;
    D3DLOCKED_RECT lock{};
    if(FAILED(tex->LockRect(0,&lock,nullptr,0))) {tex->Release();return nullptr;}
    for(int y=0;y<h;y++) {
        auto *row=reinterpret_cast<unsigned *>(static_cast<char *>(lock.pBits)+y*lock.Pitch);
        for(int x=0;x<w;x++) {
            unsigned sum=0;
            for(int v=1;v<8;v+=2)for(int u=1;u<8;u+=2)
                sum+=mask.sample(l+(8*x+u)*(r-l)/(8*w),t+(8*y+v)*(b-t)/(8*h));
            row[x]=0x00ffffffu|(((sum+8)>>4)<<24);
        }
    }
    if(FAILED(tex->UnlockRect(0))){tex->Release();return nullptr;}
    entry.clear();
    i.texture=tex;
    i.material=*white;
    i.table=white->textureTable[0];
    i.image=*i.table.u.image;
    i.material.info.name="bo1_title";
    i.image.name=bo1PromptImage;
    i.image.width=static_cast<unsigned short>(w);
    i.image.height=static_cast<unsigned short>(h);
    i.image.levelCount=1;
    i.image.streaming=0;
    i.image.pixels=nullptr;
    i.image.texture.map=tex;
    i.table.samplerState=0x72;
    i.table.u.image=&i.image;
    i.material.textureTable=&i.table;
    return &i.material;
}
