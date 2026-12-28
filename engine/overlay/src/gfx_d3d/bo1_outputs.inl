// Front end owns Windows topology, seat choices and popup lifetime.
// Commit routing between frames, after the previous render has drained.
// Each additional monitor owns its own D3D9 color buffer and swap chain.
// Depth and intermediate surfaces are reused serially by the stock renderer.
#include <client/bo1_screens.h>
#include <win32/native4_qa.h>
#include <d3dx9.h>
#include <vector>
#include <algorithm>
#include <string>
#include <cstdio>
extern void BO1_RefreshOutput();
extern void N4_Capture(IDirect3DSwapChain9 *, int);
namespace PlayerDisplay {
struct Display : Screen {
    HMONITOR monitor{};
    RECT rect{};
    WCHAR device[CCHDEVICENAME]{};
    std::wstring id;
};
struct Output {
    HWND window{};
    IDirect3DSwapChain9 *chain{};
    IDirect3DSurface9 *color{}, *resolve{};
    RECT crop{};
    int width{},height{},screenIndex{-1};
    unsigned seats{};
    void release(){
        if(resolve)resolve->Release();
        if(color)color->Release();
        if(chain)chain->Release();
        resolve=color=nullptr;chain=nullptr;seats=0;
    }
};
static Output extra[3], primary;
static int hostWidth,hostHeight;
int pointerWidth(int fallback){return hostWidth?hostWidth:fallback;}
int pointerHeight(int fallback){return hostHeight?hostHeight:fallback;}
static int routes[4], groups, numSeats, lastW,lastH;
static LocalClientViewport rects[4];
static std::vector<Display> all;
static std::wstring choices[4], original;
static unsigned generation,installedGeneration;
static LONG volatile dirty=1,failed,reset,movePending;
static bool changed, inSession, wasSplit, moved;
static DWORD nextProbe, errorUntil;
static SRWLOCK guard=SRWLOCK_INIT;
static int fakeCount;
static bool simulation() {
    static const bool enabled=N4_BackgroundTest() && std::getenv("NEXO_QA_DISPLAYS");
    return enabled;
}
static bool liveTest(){
    return simulation() && !strcmp(std::getenv("NEXO_QA_DISPLAYS"),"tv");
}
int count(){return int(all.size());}
const Screen &screen(int i){return all[i];}
unsigned revision(){return generation;}
bool error(){return int(errorUntil-GetTickCount())>0 && errorUntil;}
void scan(){InterlockedExchange(&dirty,1);}
static int find(const std::wstring &id){
    for(int i=0;i<count();++i)if(all[i].id==id)return i;
    return -1;
}
int current(int k){return unsigned(k)<4 ? find(choices[k]):-1;}
void choose(int k,int i){
    if(unsigned(k)>=unsigned(numSeats) || unsigned(i)>=all.size())return;
    if(choices[k]==all[i].id && !error())return;
    choices[k]=all[i].id;
    changed=true;errorUntil=0;
}
static BOOL CALLBACK enumerate(HMONITOR monitor,HDC,LPRECT,LPARAM user) {
    MONITORINFOEXW info{};info.cbSize=sizeof info;
    if(!GetMonitorInfoW(monitor,&info))return TRUE;
    Display d{};
    d.monitor=monitor; d.rect=info.rcMonitor;
    d.width=d.rect.right-d.rect.left;d.height=d.rect.bottom-d.rect.top;
    if(d.width<=0 || d.height<=0)return TRUE;
    d.main=(info.dwFlags&MONITORINFOF_PRIMARY)!=0;
    wcscpy_s(d.device,info.szDevice);
    d.id=info.szDevice;
    const auto n=d.id.find_last_not_of(L"0123456789");
    d.number=_wtoi(d.device+n+1);
    strcpy_s(d.name,"Display");
    reinterpret_cast<std::vector<Display>*>(user)->push_back(d);
    return TRUE;
}
static const char *connector(unsigned id) {
    switch(id) {
    case 0:return "VGA";
    case 4:return "DVI";
    case 5:return "HDMI";
    case 10:return "DisplayPort";
    case 6:case 11:case 13:case 0x80000000u:return "Internal";
    case 15:return "Miracast";
    case 16:return "Indirect";
    case 17:return "Virtual";
    case 18:return "USB-C";
    default:return "";
    }
}
static void identify(std::vector<Display> &list){
    UINT32 n=0,m=0;
    if(GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS,&n,&m)!=ERROR_SUCCESS || !n || !m)return;
    std::vector<DISPLAYCONFIG_PATH_INFO> paths(n);
    std::vector<DISPLAYCONFIG_MODE_INFO> modes(m);
    if(QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS,&n,paths.data(),&m,modes.data(),nullptr)!=ERROR_SUCCESS)return;
    for(UINT32 i=0;i<n;++i){
        const auto &src=paths[i].sourceInfo;const auto &dest=paths[i].targetInfo;
        DISPLAYCONFIG_SOURCE_DEVICE_NAME s{};
        s.header={DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME,sizeof s,src.adapterId,src.id};
        DISPLAYCONFIG_TARGET_DEVICE_NAME t{};
        t.header={DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME,sizeof t,dest.adapterId,dest.id};
        if(DisplayConfigGetDeviceInfo(&s.header) || DisplayConfigGetDeviceInfo(&t.header))continue;
        for(auto &d:list)if(!_wcsicmp(d.device,s.viewGdiDeviceName)){
            if(d.port[0]) {
                char name[80]{};
                WideCharToMultiByte(CP_ACP,0,t.monitorFriendlyDeviceName,-1,name,sizeof name,nullptr,nullptr);
                char both[80];
                snprintf(both,sizeof both,"%.32s + %.32s",d.name,name[0]?name:"Display");
                strcpy_s(d.name,both);
                strcpy_s(d.port,"Clone");continue;
            }
            if(t.monitorDevicePath[0])d.id=t.monitorDevicePath;
            if(t.monitorFriendlyDeviceName[0])
                WideCharToMultiByte(CP_ACP,0,t.monitorFriendlyDeviceName,-1,d.name,sizeof d.name,nullptr,nullptr);
            strcpy_s(d.port,connector(dest.outputTechnology));
        }
    }
}
static int windowIndex(){
    auto monitor=MonitorFromWindow(dx.windows[0].hwnd,MONITOR_DEFAULTTONEAREST);
    for(int i=0;i<count();++i)if(monitor==all[i].monitor)return i;
    for(int i=0;i<count();++i)if(all[i].main)return i;
    return 0;
}
static void refresh(){
    auto now=GetTickCount();
    const bool force=InterlockedExchange(&dirty,0)!=0;
    if(!force && int(now-nextProbe)<0)return;
    nextProbe=now+5000;
    std::vector<Display> list;
    EnumDisplayMonitors(nullptr,nullptr,enumerate,LPARAM(&list));
    if(list.empty()){scan();return;}

    std::sort(list.begin(),list.end(),[](const Display&a,const Display&b){return a.number<b.number;});
    if(simulation()){
        const int extraCount=fakeCount;
        for(int j=0;j<extraCount;++j){
            Display d{};d.number=91+j;
            d.id=std::wstring(L"test-")+wchar_t(L'A'+j);
            strcpy_s(d.name,j?"QA 4:3":"QA 16:9");
            strcpy_s(d.port,"TEST");
            d.width=j?800:1280; d.height=j?600:720;
            d.rect={0,0,d.width,d.height};list.push_back(d);
        }
    }
    // Geometry-only watchdog. Querying display paths and EDID on every
    // poll can stall rendering on hybrid laptops when the other GPU sleeps.
    if(!force && list.size()==all.size()){
        bool same=true;
        for(size_t i=0;i<list.size();++i)
            if(all[i].monitor!=list[i].monitor || all[i].main!=list[i].main ||
               !EqualRect(&all[i].rect,&list[i].rect) || wcscmp(all[i].device,list[i].device)){
                same=false;break;
            }
        if(same)return;
    }
    for(auto &d:list)if(d.monitor){
        DISPLAY_DEVICEW dd{};dd.cb=sizeof dd;
        if(EnumDisplayDevicesW(d.device,0,&dd,0)){
            WideCharToMultiByte(CP_ACP,0,dd.DeviceString,-1,d.name,sizeof d.name,nullptr,nullptr);
            if(dd.DeviceID[0])d.id=std::wstring(dd.DeviceID)+L"|"+d.device;
        }
    }
    identify(list);
    bool equal=list.size()==all.size();
    for(size_t i=0;equal && i<list.size();i++)
        equal=list[i].id==all[i].id && list[i].monitor==all[i].monitor &&
              list[i].number==all[i].number && list[i].main==all[i].main &&
              EqualRect(&list[i].rect,&all[i].rect) && !strcmp(list[i].port,all[i].port) && !strcmp(list[i].name,all[i].name);
    if(equal)return;
    all.swap(list); ++generation;changed=true;
    if(N4_BackgroundTest())for(auto &d:all){
        char s[188];snprintf(s,sizeof s,"Display %d %s %s %dx%d",d.number,d.name,d.port,d.width,d.height);
        BO1_Trace(s);
    }
}
static void closeWindows(){
    primary.release();
    hostWidth=hostHeight=0;installedGeneration=0;
    for(auto &o:extra) {
        o.release();
        if(o.window)DestroyWindow(o.window);
        o.window=nullptr;
    }
    groups=0;
}
void detach(){
    AcquireSRWLockExclusive(&guard);
    primary.release();
    for(auto &o:extra)o.release();
    InterlockedExchange(&movePending,0);
    InterlockedExchange(&reset,1);
    ReleaseSRWLockExclusive(&guard);
}
// The game HWND belongs to the renderer, which can be waiting for the
// frontend while it commits a layout. Never call SetWindowPos for that
// window synchronously from the frontend. Consume the move before Present.
struct Move { HWND wnd; HMONITOR monitor; int number,x,y,w,h; bool show,hide; };
static Move pending{};
static bool moveGame(int target){
    if((simulation() && !liveTest()) || target<0)return true;
    HWND wnd=dx.windows[0].hwnd;
    if(!wnd)return false;
    const auto &d=all[target];
    const auto &r=d.rect;
    int w=d.width,h=d.height;
    if(GetWindowLongW(wnd,GWL_STYLE)&WS_CAPTION){
        RECT old{}; GetWindowRect(wnd,&old);
        w=(std::min)(w,int(old.right-old.left));h=(std::min)(h,int(old.bottom-old.top));
    }
    const bool preview=liveTest() && d.id!=original && !d.main;
    pending={wnd,d.monitor,d.number,(r.left+r.right-w)/2,(r.top+r.bottom-h)/2,w,h,preview,liveTest() && !preview};
    InterlockedExchange(&movePending,windowIndex()!=target);
    return true;
}
static void applyMove(){
    if(!movePending)return;
    AcquireSRWLockExclusive(&guard);
    Move m=pending;
    const bool go=InterlockedExchange(&movePending,0)!=0;
    ReleaseSRWLockExclusive(&guard);
    if(!go || !m.wnd || m.wnd!=dx.windows[0].hwnd)return;
    UINT flags=SWP_NOACTIVATE|SWP_NOOWNERZORDER;
    if(!m.show)flags|=SWP_NOZORDER;
    if(m.show)flags|=SWP_SHOWWINDOW;
    if(m.hide)flags|=SWP_HIDEWINDOW;
    if(GetWindowThreadProcessId(m.wnd,nullptr)!=GetCurrentThreadId() ||
       !SetWindowPos(m.wnd,HWND_TOP,m.x,m.y,m.w,m.h,flags) ||
       MonitorFromWindow(m.wnd,MONITOR_DEFAULTTONULL)!=m.monitor){
        BO1_Trace("Host window move failed");
        InterlockedExchange(&failed,1);
        scan();return;
    }
    if(liveTest()){
        char msg[96];snprintf(msg,sizeof msg,"Host window display=%d visible=%d",m.number,!!IsWindowVisible(m.wnd));
        BO1_Trace(msg);
    }
    BO1_RefreshOutput();
}
static bool create(Output &o,const Display &d,int w,int h,bool host=false){
    if(o.chain && o.width==d.width && o.height==d.height && o.screenIndex==d.number)
        return true;
    o.release();
    if(o.window){DestroyWindow(o.window);o.window=nullptr;}
    o.width=d.width;o.height=d.height;o.screenIndex=d.number;
    if(!host){
        // Extra windows never take gamepad, mouse or keyboard focus.
        o.window=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,L"STATIC",L"",
            WS_POPUP|SS_BLACKRECT,d.rect.left,d.rect.top,d.width,d.height,
            nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
        if(!o.window || (d.monitor && MonitorFromWindow(o.window,MONITOR_DEFAULTTONULL)!=d.monitor))return false;
    }
    D3DSURFACE_DESC desc{};
    auto *frame=gfxRenderTargets[R_RENDERTARGET_FRAME_BUFFER].surface.color;
    if(!frame || FAILED(frame->GetDesc(&desc)) || desc.Width!=w || desc.Height!=h)return false;
    D3DPRESENT_PARAMETERS pp{};
    pp.BackBufferWidth=d.width;pp.BackBufferHeight=d.height;
    pp.BackBufferFormat=desc.Format; pp.BackBufferCount=1;
    pp.SwapEffect=D3DSWAPEFFECT_DISCARD;pp.hDeviceWindow=host?dx.windows[0].hwnd:o.window;
    pp.Windowed=TRUE; pp.PresentationInterval=D3DPRESENT_INTERVAL_IMMEDIATE;
    auto *device=dx.device;
    if(FAILED(device->CreateAdditionalSwapChain(&pp,&o.chain)))return false;
    if(host){o.color=frame;frame->AddRef();}
    else if(FAILED(device->CreateRenderTarget(w,h,desc.Format,desc.MultiSampleType,desc.MultiSampleQuality,
        FALSE,&o.color,nullptr)))return false;
    if(desc.MultiSampleType!=D3DMULTISAMPLE_NONE &&
       FAILED(device->CreateRenderTarget(w,h,desc.Format,D3DMULTISAMPLE_NONE,0,FALSE,&o.resolve,nullptr)))return false;
    const int cw=(std::min)(w,MulDiv(h,d.width,d.height));
    const int ch=(std::min)(h,MulDiv(w,d.height,d.width));
    if(cw<2 || ch<2)return false;
    // Align half resolution effects and the seams between adjacent seats.
    o.crop={0,0,(std::min)(w,cw+(cw&1)),(std::min)(h,ch+(ch&1))};
    return true;
}
static bool install(int w,int h,int seats) {
    const int main=current(0);
    if(main<0 || !moveGame(main))return false;
    moved=all[main].id!=original;
    // A DISCARD swap chain cannot present a source rectangle. When the
    // host moves to another aspect ratio, resolve it just like a guest,
    // targeting the game's own HWND so keyboard and focus stay with P1.
    hostWidth=hostHeight=0;
    Display target=all[main];
    RECT client{};
    if((!movePending || (GetWindowLongW(dx.windows[0].hwnd,GWL_STYLE)&WS_CAPTION)) &&
       GetClientRect(dx.windows[0].hwnd,&client) && client.right>0 && client.bottom>0){
        target.width=client.right;target.height=client.bottom;
    }
    if(abs(w-MulDiv(h,target.width,target.height))>2 && (!simulation() || liveTest())){
        if(!create(primary,target,w,h,true))return false;
        hostWidth=primary.crop.right;hostHeight=primary.crop.bottom;
    }
    int ids[4]={main}, sizes[4]{}, ranks[4]{};
    groups=1;
    for(int k=0;k<seats;k++){
        int i=current(k),g=0;
        if(i<0)return false;
        while(g<groups && ids[g]!=i)++g;
        if(g==groups){
            ids[g]=i;
            if(!create(extra[g-1],all[i],w,h))return false;
            ++groups;
        }
        routes[k]=g;ranks[k]=sizes[g]++;
    }
    for(int k=0;k<seats;k++){
        const int g=routes[k];
        int width=g?extra[g-1].crop.right:pointerWidth(w), height=g?extra[g-1].crop.bottom:pointerHeight(h);
        if(!CL_CalculateLocalClientViewport(width,height,ranks[k],sizes[g],&rects[k]))return false;
        if(N4_BackgroundTest()){
            const auto &r=rects[k];char s[192];
            snprintf(s,sizeof s,"Routing J%d display=%d group=%d rank=%d total=%d rect=%d,%d,%d,%d",
                k+1,all[ids[g]].number,g,ranks[k],sizes[g],r.x,r.y,r.width,r.height);
            BO1_Trace(s);
        }
    }
    // Keep unused swap chains in a bounded per-session pool. Reassigning a
    // seat need not destroy an output just used by the presentation thread.
    for(int i=groups-1;i<3;++i)if(extra[i].window && IsWindowVisible(extra[i].window))
        ShowWindow(extra[i].window,SW_HIDE);
    for(int i=1;i<groups;++i)if(!N4_BackgroundTest() || (liveTest() && !all[ids[i]].main)){
        HWND wnd=extra[i-1].window;
        if(!SetWindowPos(wnd,HWND_TOP,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW))return false;
        if(liveTest()){
            RECT r{};GetWindowRect(wnd,&r);char msg[140];
            snprintf(msg,sizeof msg,"Output visible=%d monitor=%d rect=%ld,%ld,%ld,%ld",
                 !!IsWindowVisible(wnd),all[ids[i]].number,r.left,r.top,r.right,r.bottom);
            BO1_Trace(msg);
        }
    }
    return true;
}
bool frame(bool split,bool requested,int seats,int w,int h){
    if(!inSession && (!split || !requested))return false;
    if(!dx.device || !dx.windowCount || w<1 || h<1)return false;
    if(InterlockedExchange(&reset,0))changed=true;
    const bool rollback=InterlockedExchange(&failed,0)!=0;
    // A common frame (map loading, Zombies results) has no second
    // camera. The monitors still belong to this session until it ends.
    if(requested && (split || inSession)){
        refresh();
        if(all.empty())return false;
        if(!inSession){
            original=all[windowIndex()].id;
            for(auto &c:choices)c=original;
            inSession=true;changed=true;
        }
        if(current(0)<0)choices[0]=all[windowIndex()].id;
        for(auto &c:choices)if(find(c)<0)c=choices[0];
    }
    if(!requested)split=false;
    if(!changed && !rollback && requested && split==wasSplit && seats==numSeats && w==lastW && h==lastH)
        return false;
    R_SyncRenderThread();
    AcquireSRWLockExclusive(&guard);
    if(!requested || generation!=installedGeneration || w!=lastW || h!=lastH)
        closeWindows();
    installedGeneration=generation;
    numSeats=seats;lastW=w;lastH=h;
    if(!requested){
        if(moved)moveGame(find(original));
        moved=inSession=false;all.clear();scan();
        for(auto &c:choices)c.clear();
    }else if(rollback || !install(w,h,seats)){
        InterlockedExchange(&movePending,0);
        closeWindows();
        BO1_Trace("Display unavailable, returning local views to the game window");
        errorUntil=GetTickCount()+6000;
        for(auto &c:choices)c=all[windowIndex()].id;
        scan();
    }
    wasSplit=split;changed=false;
    ReleaseSRWLockExclusive(&guard);
    return true;
}
bool bounds(int w,int h,int k,int seats,LocalClientViewport *out){
    if(!wasSplit || !out || !groups || (groups<2 && !hostWidth) || w!=lastW || h!=lastH || numSeats!=seats || unsigned(k)>=unsigned(seats))return false;
    *out=rects[k];return true;
}
// The backend can receive fewer than four views during a respawn. Record
// the actual submitter rather than assuming the view index is its seat.
struct Submitted {const void *data;int slot[4];};
static Submitted submitted[8]{};
void tag(const void *data,int view,int slot){
    if(groups<2 || view<1 || view>3)return;
    for(auto &s:submitted)if(!s.data || s.data==data){
        s.data=data;s.slot[view]=slot;return;
    }
}
static thread_local bool routed;
void draw(const GfxBackEndData *data,int view,bool hud=false){
    auto drawView=hud ? RB_StandardRenderCommands : RB_Draw3DInternal;
    auto *info=(GfxViewInfo *)&data->viewInfo[view];
    if(!view || groups<2 || !wasSplit){drawView(info);return;}
    int k=-1;
    for(auto &s:submitted)if(s.data==data){k=s.slot[view];break;}
    if(k<1 || k>=numSeats){InterlockedExchange(&failed,1);return;}
    const int g=routes[k];
    if(!g){drawView(info);return;}
    auto &o=extra[g-1];
    if(!o.color)return;
    if(!hud && !o.seats)dx.device->ColorFill(o.color,nullptr,0xff000000);
    auto &frame=gfxRenderTargets[R_RENDERTARGET_FRAME_BUFFER].surface.color;
    auto *saved=frame;
    auto &sceneColor=gfxRenderTargets[R_RENDERTARGET_SCENE].surface.color;
    const bool shared=sceneColor==saved;
    const bool bound=gfxCmdBufState.renderTargetId==R_RENDERTARGET_FRAME_BUFFER ||
                     (shared && gfxCmdBufState.renderTargetId==R_RENDERTARGET_SCENE);
    frame=o.color;
    if(shared)sceneColor=o.color;
    if(bound)
        dx.device->SetRenderTarget(0,frame);
    drawView(info);
    frame=saved;
    if(shared)sceneColor=saved;
    if(gfxCmdBufState.renderTargetId==R_RENDERTARGET_FRAME_BUFFER ||
       (shared && gfxCmdBufState.renderTargetId==R_RENDERTARGET_SCENE))
        dx.device->SetRenderTarget(0,saved);
    o.seats|=1u<<k;
    routed=true;
}
static volatile LONG photo;
static void capture(IDirect3DSurface9 *surface,int g,LONG id){
    if(!surface || !id || !simulation())return;
    char path[128];
    snprintf(path,sizeof path,"output-%lu-%ld-%d.png",GetCurrentProcessId(),id,g);
    D3DXSaveSurfaceToFileA(path,D3DXIFF_PNG,surface,nullptr,nullptr);
}
// The raw back buffer can include unused pixels when the monitor aspect
// differs. QA must read the same scaled primary surface the player sees.
static bool capturePrimary(){return N4_BackgroundTest() && hostWidth && primary.chain;}
static HRESULT present(){
    applyMove();
    HRESULT mainResult=D3D_OK;
    AcquireSRWLockShared(&guard);
    // The menu is generated one frame ahead of the backend.
    static LONG nextPhoto;
    LONG id=nextPhoto;
    nextPhoto=InterlockedExchange(&photo,0);
    if(id && !hostWidth)capture(gfxRenderTargets[R_RENDERTARGET_FRAME_BUFFER].surface.color,0,id);
    for(int g=groups-1;g>=0;--g){
        auto &o=g?extra[g-1]:primary;
        if(!o.chain || (!g && !hostWidth))continue;
        // Do not show another player's private menu during a missing
        // snapshot. Keep the last presented frame until this camera resumes.
        if(g && wasSplit && (!routed || !o.seats))continue;
        IDirect3DSurface9 *dest=nullptr;
        HRESULT hr=o.chain->GetBackBuffer(0,D3DBACKBUFFER_TYPE_MONO,&dest);
        if(SUCCEEDED(hr)){
            auto *source=wasSplit?o.color:gfxRenderTargets[R_RENDERTARGET_FRAME_BUFFER].surface.color;
            if(!source)hr=D3DERR_DEVICELOST;
            if(o.resolve && SUCCEEDED(hr)){
                hr=dx.device->StretchRect(source,nullptr,o.resolve,nullptr,D3DTEXF_NONE);
                source=o.resolve;
            }
            // A full-screen scoreboard must fit the TV without cropping
            // columns or stretching a 16:10 frame to 16:9.
            RECT fit{0,0,o.width,o.height};
            if(!wasSplit && SUCCEEDED(hr)){
                const int w=(std::min)(o.width,MulDiv(o.height,lastW,lastH));
                const int h=(std::min)(o.height,MulDiv(o.width,lastH,lastW));
                fit.left=(o.width-w)/2;fit.right=fit.left+w;
                fit.top=(o.height-h)/2;fit.bottom=fit.top+h;
                if(w!=o.width || h!=o.height)hr=dx.device->ColorFill(dest,nullptr,0xff000000);
            }
            if(SUCCEEDED(hr)){
                const RECT *src=wasSplit?&o.crop:nullptr;
                hr=dx.device->StretchRect(source,src,dest,&fit,D3DTEXF_LINEAR);
                if(FAILED(hr))hr=dx.device->StretchRect(source,src,dest,&fit,D3DTEXF_NONE);
            }
            if(SUCCEEDED(hr))capture(dest,g,id);
            if(!g && SUCCEEDED(hr) && capturePrimary()) N4_Capture(o.chain,0);
            dest->Release();
            if(SUCCEEDED(hr))hr=o.chain->Present(nullptr,nullptr,nullptr,nullptr,0);
            if(id && simulation()){
                char msg[128];snprintf(msg,sizeof msg,"Output %d photo=%ld Present=0x%08lx",g,id,hr);
                BO1_Trace(msg);
            }
        }
        if(!g)mainResult=hr;
        if(FAILED(hr) && hr!=D3DERR_DEVICELOST)InterlockedExchange(&failed,1);
        o.seats=0;
    }
    routed=false;
    if(!hostWidth || !primary.chain || FAILED(mainResult))
        mainResult=dx.device->Present(nullptr,nullptr,nullptr,nullptr);
    ReleaseSRWLockShared(&guard);
    return mainResult;
}
void testOutputs(int n){if(simulation()){fakeCount=n;scan();}}
void testPhoto(int id){if(simulation())InterlockedExchange(&photo,id);}
}
