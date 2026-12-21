if(step==1){
    if(!Named(name,NexoLan::zombies?"main_online":"main_text"))return;
    if(!action(NexoLan::zombies?"online_button1":nullptr,NexoLan::zombies?nullptr:"open live_flyout"))N4_TestFailure("no Online");
    step=300;return;
}
if(step==300){
    if(!Online::entry)N4_TestFailure("missing account card");
    BO1_CaptureMenu("online_access");step=301;return;
}
if(step==301 && std::getenv("NEXO_QA_HOST_ONLY")){
    for(int n=0;n<6 && Online::Access::index!=5;++n)press(K_DOWNARROW);
    press(K_ENTER);step=315;return;
}
if(step==315){
    if(Online::tab!=1 || !Online::standalone || NexoOnline::pending())N4_TestFailure("host independence");
    press(K_ESCAPE);if(!Online::entry)N4_TestFailure("host back");
    press(K_ENTER);
    if(Named(std::getenv("NEXO_QA_HOST_ONLY"),"open"))press(K_DOWNARROW);
    if(Named(std::getenv("NEXO_QA_HOST_ONLY"),"nexo"))press(K_END);
    if(joining && std::getenv("NEXO_QA_ICE")){press(K_DOWNARROW);press(K_DOWNARROW);}
    step=316;return;
}
if(step==316){BO1_CaptureMenu("host_choice");step=317;return;}
if(step==317){press(K_ENTER);step=318;return;}
// Two local test processes only. The synthetic invitation is exchanged
// through a short-lived local mapping, never the user's clipboard or files.
if(step==318 && std::getenv("NEXO_QA_ICE")){
    if(!Online::Pair::open || Online::Pair::hosting==joining || Online::Pair::stun)N4_TestFailure("P2P panel");
    BO1_CaptureMenu("ice_pair");step=320;return;
}
if(step>=320 && step<=325){
    namespace ice=NexoLan::Ice;
    struct Exchange {LONG offerReady,answerReady;char offer[ice::maxCode],answer[ice::maxCode];};
    static HANDLE handle=nullptr;
    static Exchange *exchange=nullptr;
    if(!handle){
        const char *tag=std::getenv("NEXO_QA_ICE");
        if(!tag || std::strlen(tag)!=32 || std::strspn(tag,"0123456789abcdef")!=32)N4_TestFailure("test id");
        handle=CreateFileMappingA(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(Exchange),va("Local\\NexoQa%s",tag));
        if(handle)exchange=static_cast<Exchange*>(MapViewOfFile(handle,FILE_MAP_ALL_ACCESS,0,0,sizeof(Exchange)));
        if(!exchange)N4_TestFailure("IPC fixture");
    }
    if(step==320){
        if(joining){
            if(ice::phase()==ice::Phase::Idle){press(K_ENTER);return;}
            if(ice::phase()==ice::Phase::Gathering)return;
            if(!ice::exportCode(exchange->answer))N4_TestFailure("guest pass");
            Online::Pair::passSent=true;
            InterlockedExchange(&exchange->answerReady,1);
        }else{
            if(!InterlockedCompareExchange(&exchange->answerReady,0,1))return;
            if(!ice::begin(true,false,exchange->answer))N4_TestFailure("host pass");
            SecureZeroMemory(exchange->answer,sizeof exchange->answer);
        }
        step=321;return;
    }
    if(step==321){
        if(joining){
            if(!InterlockedCompareExchange(&exchange->offerReady,1,1))return;
            if(!ice::connect(exchange->offer))N4_TestFailure("ICE offer");
            SecureZeroMemory(exchange->offer,sizeof exchange->offer);
        }else{
            if(ice::phase()==ice::Phase::Gathering)return;
            if(!ice::exportCode(exchange->offer))N4_TestFailure("host link");
            Online::Pair::copied=true;
            InterlockedExchange(&exchange->offerReady,1);
        }
        step=322;return;
    }
    if(step==322){
        if(!joining){
            static bool capturedLink=false;
            if(!capturedLink){BO1_CaptureMenu("ice_clock");capturedLink=true;return;}
            if(!InterlockedCompareExchange(&exchange->answerReady,0,1))return;
            if(!ice::connect(exchange->answer))N4_TestFailure("ICE answer");
            SecureZeroMemory(exchange->answer,sizeof exchange->answer);
        }else{
            if(ice::phase()==ice::Phase::Gathering)return;
            if(!ice::exportCode(exchange->answer))N4_TestFailure("ICE guest reply");
            Online::Pair::copied=true;
            InterlockedExchange(&exchange->answerReady,1);
            press(K_ENTER);
        }
        step=323;return;
    }
    if(step==323){
        if(ice::phase()==ice::Phase::Failed)N4_TestFailure("ICE timeout");
        if(!ice::active())return;
        BO1_CaptureMenu("ice_connected");
        if(Online::row!=0 || ice::count()!=1)N4_TestFailure("ICE result");
        UnmapViewOfFile(exchange);CloseHandle(handle);handle=nullptr;exchange=nullptr;
        BO1_Trace("ICE paired without STUN");step=324;return;
    }
    press(K_ENTER);
    if(!Party::showing() || Party::page!=Party::Page::Name || !ice::active())N4_TestFailure("P2P name");
    step=26;return;
}
if(step==318){
    BO1_Trace(va("host result menu=%s page=%d",name,int(Party::page)));
    if(Online::active() || NexoOnline::pending())N4_TestFailure("host did not open");
    if(Named(std::getenv("NEXO_QA_HOST_ONLY"),"open")){
        if(!Named(name,NexoLan::zombies?"openblops_zombie_host":"menu_xboxlive_privatelobby"))N4_TestFailure("OpenBLOPS host");
    }else if(Party::page!=Party::Page::Name || !Party::showing())N4_TestFailure("secure host");
    BO1_CaptureMenu("host_native");BO1_Trace("independent host PASS");step=104;return;
}
if(step==301){
    press(K_F2);
    if(Party::page!=Party::Page::InputName)N4_TestFailure("profile input");
    type("NexoQA");
    if(std::strcmp(Party::draft,"NexoQA"))N4_TestFailure("profile typing");
    step=302;return;
}
if(step==302){
    BO1_CaptureMenu("online_keyboard");step=306;return;
}
if(step==306){
    press(K_F4);
    if(Party::Osk::edit.layer!=Party::Osk::Layer::Symbols ||
       Party::Osk::edit.cursor!=6 || Party::Osk::character(10)!='-')N4_TestFailure("profile symbols");
    step=307;return;
}
if(step==307){
    BO1_CaptureMenu("online_symbols");step=308;return;
}
if(step==308){
    press(K_F4);
    if(Party::Osk::edit.layer!=Party::Osk::Layer::Letters ||
       std::strcmp(Party::draft,"NexoQA"))N4_TestFailure("profile letters");
    step=303;return;
}
if(step==303){
    press(K_ENTER);
    if(Online::Access::handle!="NexoQA")N4_TestFailure("profile edited");
    press(K_F5);
    if(Online::Access::load()!="NexoQA")N4_TestFailure("profile store");
    press(K_F5);
    if(!Online::Access::load().empty())N4_TestFailure("profile forget");
    press(K_DOWNARROW);
    if(Online::Access::index!=3)N4_TestFailure("guest option");
    step=304;return;
}
if(step==304){
    BO1_CaptureMenu("online_guest");step=309;return;
}
if(step==309){
    if(!Party::openInput(true,[](const char *){}))N4_TestFailure("keyboard layers");
    press(K_F4);step=310;return;
}
if(step==310){
    BO1_CaptureMenu("keyboard_symbols");step=311;return;
}
if(step==311){
    press(K_F3);step=312;return;
}
if(step==312){
    BO1_CaptureMenu("keyboard_accents");step=313;return;
}
if(step==313){
    press(K_F3);
    if(Party::Osk::edit.layer!=Party::Osk::Layer::Letters)N4_TestFailure("keyboard return");
    press(K_ESCAPE);
    if(Party::inputOpen() || !Online::entry)N4_TestFailure("keyboard escape");
    BO1_Trace("T5 keyboard layers PASS");
    step=305;return;
}
if(step==305){
    press(K_ENTER);
    if(Online::entry || !nexoGuest || !Online::profile.empty())N4_TestFailure("guest activation");
    BO1_Trace("T5 access PASS");step=2;return;
}
if(step==2){
    if(!Named(name,NexoLan::zombies?"menu_xboxlive":"live_flyout"))return;
    for(int i=0;i<dc->menuCount;++i){
        auto *m=dc->Menus[i];
        if(!m || !m->window.name || (!std::strstr(m->window.name,"leader") && !std::strstr(m->window.name,"friend")))continue;
        BO1_Trace(va("T5 art menu=%s",m->window.name));
        for(int j=0;j<m->itemCount;++j){
            auto &w=m->items[j]->window;
            if(w.background && w.rectClient.w>=230)
                BO1_Trace(va("T5 art %s %.1f %.1f",Material_GetName(w.background),w.rectClient.w,w.rectClient.h));
        }
    }
    if(NexoLan::zombies){if(!action("directory_zombie_browser",nullptr))N4_TestFailure("T5 browser entry");}
    else if(!action(nullptr,"server_browser"))Menus_OpenByName(0,dc,"server_browser_unranked");
    ++step;return;
}
if(step>=3 && step<=7){
    if(!bo1pad::Online::active()){N4_TestFailure("online closed");return;}
    if(step==3 && NexoOnline::pending())return;
    if(step==3 && !bo1pad::Online::data.valid)N4_TestFailure("directory HTTPS");
    const char* shots[]={"online_browser","online_host","online_friends","online_recent","online_invites"};
    static bool shot=false;
    if(!shot){if(bo1pad::Online::tab!=step-3)N4_TestFailure("T5 tab");BO1_CaptureMenu(shots[step-3]);shot=true;return;}
    shot=false;if(step!=7)press(K_RIGHTARROW);++step;return;
}
if(step==8){
    press(K_ESCAPE);
    if(bo1pad::Online::active())N4_TestFailure("T5 close");
    BO1_Trace("T5 menu PASS");
    step=104;
}
