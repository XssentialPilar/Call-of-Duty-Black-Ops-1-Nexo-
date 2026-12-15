// The PC UI indexes all dynamic window flags with context 0. Keep a private
// copy of the native menu, local variables, item focus and animation clocks
// for every guest. Never give a guest the host's menu registry or key catcher.
#ifdef KISAK_SP
static constexpr const char *pauseRoot="pausedmenu";
#else
static constexpr const char *pauseRoot="class";
#endif
struct PausePage {
    menuDef_t menu{};
    menuDef_t *source=nullptr;
    std::list<ItemCopy> copies;
    std::vector<itemDef_s*> items;
};
struct SeatMenu {
    unsigned held=~0u;
    int repeat=0;
    UiContext context{};
    std::list<PausePage> pages;
};
static SeatMenu seats[4];
static bool restricted(const itemDef_s *it) {
    for(auto word:{"restart","leavegame","quit","endgame","savegame","disconnect","map_restart"})
        if(HasAction(it,word))return true;
    return false;
}
static bool addPage(SeatMenu &seat,const char *name,bool root) {
    auto *src=Menus_FindByName(&UI_GetInfo(0)->uiDC,name);
    if(!src || !src->items || src->itemCount<1 || src->itemCount>2048)return false;
    seat.pages.emplace_back();
    auto &page=seat.pages.back();
    page.source=src;
    auto &m=page.menu;
    m=*src;
    m.onKey=nullptr;
    m.onEvent=nullptr;
    m.window.dynamicFlags[0]=6;
    m.fadeTimeCounter=m.slideTimeCounter=-1;
    m.cursorItem[0]=-1;
    page.items.reserve(src->itemCount);
    for(int i=0;i<src->itemCount;++i){
        auto *original=src->items[i];
        page.copies.emplace_back();
        CopyItem(page.copies.back(),original,&m,0);
        auto &it=page.copies.back().item;
        it.window.dynamicFlags[0]&=~3;
        page.items.push_back(&it);
    }
    if(root) {
        // Each stock PC button has two preceding background layers and
        // a trailing text layer. Keep item indices used by the expressions.
        for(int i=0;i<src->itemCount;++i)if(restricted(src->items[i])){
            for(int j=(std::max)(0,i-2);j<=(std::min)(src->itemCount-1,i+1);++j){
                auto &it=*page.items[j];
                if(j!=i && (!(it.window.staticFlags&0x100000) || it.type!=(j<i?0:1)))continue;
                it.window.dynamicFlags[0]=0;
                it.window.staticFlags|=0x100000;
                it.onEvent=nullptr;
                it.animInfo=nullptr;
            }
        }
    }
    m.items=page.items.data();
    auto &dc=seat.context;
    dc.Menus[dc.menuCount++]=&m;
    if(root) {dc.openMenuCount=1;dc.menuStack[0]={&m,0};}
    return true;
}
struct SeatScope {
    UiContext &dc;
    SeatMenu &seat;
    ScreenPlacement view,full;
    Native4GuestScope guest;
    explicit SeatScope(int k):dc(UI_GetInfo(0)->uiDC),seat(seats[k]),
        view(scrPlaceView[0]),full(scrPlaceFull),guest(k) {
        seat.context.realTime=dc.realTime;
        seat.context.frameTime=dc.frameTime;
        scrPlaceFull=scrPlaceView[0]=scrPlaceView[k];
        std::swap(dc,seat.context);
    }
    ~SeatScope(){
        std::swap(dc,seat.context);
        scrPlaceView[0]=view;
        scrPlaceFull=full;
    }
};
static void releaseSeat(SeatMenu &s) {
    UILocalVar_Shutdown(&s.context.localVars);
    s={};
}
static bool openGuest(int k) {
    auto &s=seats[k];
    releaseSeat(s);
    auto &dc=s.context;
    const auto &hostDC=UI_GetInfo(0)->uiDC;
    dc=hostDC;
    // UI strings are reference-counted, including the table keys. A shallow
    // copy lets guest focus scripts release strings still owned by the host.
    dc.localVars={};
    UILocalVar_Init(&dc.localVars);
    for(const auto &v:hostDC.localVars.table)if(v.name){
        auto *out=reinterpret_cast<UILocalVar*>(UILocalVar_FindOrCreate(&dc.localVars,v.name));
        if(!out)continue;
        if(v.type==UILOCALVAR_STRING)UILocalVar_SetString(out,const_cast<char*>(v.u.string));
        else {out->type=v.type;out->u=v.u;}
    }
    dc.menuCount=dc.openMenuCount=dc.blurMenuStackIndex=dc.isCursorVisible=0;
    dc.enableSlideAndFadeEffectForMenu=false;
    dc.cursor.x=dc.cursor.y=-1000;
    if(!addPage(s,pauseRoot,true))return false;
    SeatScope scope(k);
    auto &m=s.pages.front().menu;
    Menu_UpdatePosition(0,&m);
    Menu_FocusFirstSelectableItem(0,&scope.dc,&m);
    return Menu_GetFocused(&scope.dc)==&m;
}
static bool guestAlive(int k){
    auto &s=seats[k];
    return !s.pages.empty() && s.context.openMenuCount>0 &&
        s.context.menuStack[0].menu==&s.pages.front().menu &&
        Menu_GetFocused(&s.context)!=nullptr &&
        Menus_FindByName(&UI_GetInfo(0)->uiDC,pauseRoot)==s.pages.front().source;
}
