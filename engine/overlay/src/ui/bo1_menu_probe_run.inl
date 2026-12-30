// Never invoke onOpen, selection or network actions to obtain test coverage.
if(!std::strcmp(scenario,"menu-languages") && Named(name,"main_text") && stable==stableFrames){
    using namespace NexoMenuProbe;
    static bool permitted=[](){
        char path[MAX_PATH]{};
        const auto n=GetModuleFileNameA(nullptr,path,MAX_PATH);
        if(!n || n>=MAX_PATH)return false;
        const char *leaf=std::strrchr(path,'\\');
        return leaf && !_stricmp(leaf+1,"NexoCheck.exe") &&
               GetFileAttributesA("nexo-isolated-menu-test.flag")!=INVALID_FILE_ATTRIBUTES;
    }();
    if(!permitted){N4_TestFailure("Menu test requires isolated host");return;}
    if(complete)return;
    if(active && NexoMenuProbe::index<30)return;
    active=false;
    if(locale<0){
        original=LocalLanguage::current(LocalLanguage::Game);
        if(std::getenv("NEXO_QA_PROBE_SUBS"))
            NexoMenuProbe::subtitle=LocalLanguage::current(LocalLanguage::Subtitle);
    }
    if(++locale==13){
        complete=true;
        if(!BO1_ChooseMenuLanguage(LocalLanguage::Game,original) ||
           (NexoMenuProbe::subtitle>=0 && !BO1_ChooseMenuLanguage(LocalLanguage::Subtitle,NexoMenuProbe::subtitle))){
            N4_TestFailure("Restore test language");return;
        }
        BO1_Trace("Menu language sweep PASS");
#ifdef KISAK_SP
        if(std::getenv("NEXO_QA_CALIBRATION_ONLY"))Cbuf_AddText(0,"quit\n");
        else BO1_Switch();
#else
        Cbuf_AddText(0,"quit\n");
#endif
        return;
    }
    const int language=locales[locale];
    if(!BO1_ChooseMenuLanguage(LocalLanguage::Game,language) ||
        LocalLanguage::current(LocalLanguage::Game)!=language ||
        (NexoMenuProbe::subtitle>=0 && !BO1_ChooseMenuLanguage(LocalLanguage::Subtitle,language)) ||
        !LocalLanguage::lookup("MENU_PLAY_CAPS",false)){
        N4_TestFailure("Selecting language for menu sweep");return;
    }
    BO1_Trace(va("Menu language %d",language));
    NexoMenuProbe::index=0;frames=0;NexoMenuProbe::owner=dc;active=true;
#ifdef KISAK_SP
    if(std::getenv("NEXO_QA_CALIBRATION_ONLY")){
        // Exercise the same dialogue channel as the frontend, even on
        // frames where a new natural cue would not start. QA host only.
        const char *cue=LocalLanguage::lookup("VIDSUBTITLES_ZOMBIE_THEATER_A_VIDEO13",true);
        if(!cue || !*cue){N4_TestFailure("No calibration caption");return;}
        extern void __cdecl Con_ClearNotify(int);
        extern void __cdecl CL_ConsolePrint(int,int,const char*,int,int,int);
        Con_ClearNotify(0);
        CL_ConsolePrint(0,4,cue,4000,520,0);
        NexoMenuProbe::index=6;
    }
#endif
}
if(!std::strcmp(scenario,"menu-languages") && !NexoMenuProbe::active)return;
