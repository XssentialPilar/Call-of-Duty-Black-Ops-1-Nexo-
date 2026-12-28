// Hidden LAN/loopback QA only. Exercise the same dvars as the graphics menu,
// preserving the profile and the existing room / scoreboard scenario.
if (N4_BackgroundTest() && std::getenv("NEXO_QA_SCENE_AA")) {
    static const int restoreMode=Dvar_GetInt("r_smaa");
    static const float restoreSharp=float(Dvar_GetFloat("r_smaaSharpness"));
    static int stage=-1;
    static unsigned last=0,count=0;
    static bool snap=false;
    const char *names[]={"world_off","world_1x","world_t2x","world_s2x","world_4x","world_sharp"};
    // In Zombies CA_ACTIVE includes the full-screen intro. Do not credit
    // those frames as tests of the three individual split viewports.
#ifdef KISAK_SP
    const bool waitForSplit=stage<0 && std::getenv("NEXO_QA_LAN_SPLIT") &&
        (now-live<23500 || clients[0].snap.ps.pm_type!=0 || clients[0].snap.ps.stats[0]<=0);
#else
    constexpr bool waitForSplit=false;
#endif
    if (stage<0 && (waitForSplit || now-live<=2500) && Dvar_GetInt("r_smaa"))
        Dvar_SetIntByName("r_smaa",0);
    if(stage==6 && now-live>55000 && std::getenv("NEXO_QA_ALL_CAMERAS")){
        Dvar_SetIntByName("r_smaa",restoreMode);
        Dvar_SetFloatByName("r_smaaSharpness",restoreSharp);
        ++stage;
    }
    if (!waitForSplit && now-live>2500 && stage<6) {
        ++count;
        if (stage<0 || (now-last>=3500 && count>=10)) {
            if (stage>=0) BO1_Trace(va("SMAA scene stage=%d frames=%u ms=%u",stage,count,now-last));
            ++stage; last=now;count=0;snap=false;
            const bool all=std::getenv("NEXO_QA_ALL_CAMERAS")!=nullptr;
            Dvar_SetIntByName("r_smaa",stage==6?(all?4:restoreMode):(stage==5?4:stage));
            Dvar_SetFloatByName("r_smaaSharpness",stage==6?restoreSharp:(stage==5?1.f:0.f));
        } else if (!snap && now-last>2200) {
            BO1_CaptureMenu(names[stage]); snap=true;
        }
    }
}
// A deterministic pan in isolated game QA. The camera, HUD, depth and
// rendering still follow the production path. No changes to public sessions.
if (N4_BackgroundTest() && std::getenv("NEXO_QA_MOTION")) {
    static unsigned previous=0;
    static int phase=-1;
    static const bool objectQA=std::getenv("NEXO_QA_OBJECTS")!=nullptr;
    static const int previousObjects=Dvar_GetInt("r_filmicMotionBlurPerObject");
    const unsigned age=now-live;
    const unsigned dt=previous?now-previous:0;
    previous=now;
    const int stage=age<4500?0:age<12500?1:age<18000?2:age<24500?3:age<33500?4:age<41000?5:6;
    if (stage!=phase) {
        phase=stage;
        if(objectQA && (stage==0 || stage==4))Dvar_SetIntByName("r_filmicMotionBlurPerObject",1);
        if(objectQA && stage==6)Dvar_SetIntByName("r_filmicMotionBlurPerObject",previousObjects);
        if (stage==3) Dvar_SetIntByName("r_filmicMotionBlur",0);
        if (stage==4) {
            Dvar_SetIntByName("r_filmicMotionBlurQuality",2);
            Dvar_SetIntByName("r_filmicMotionBlur",1);
        }
        if (stage==5) Dvar_SetIntByName("r_filmicMotionBlurPerObject",0);
        BO1_Trace(va("Motion QA stage=%d enabled=%d quality=%d objects=%d",stage,
            Dvar_GetInt("r_filmicMotionBlur"),Dvar_GetInt("r_filmicMotionBlurQuality"),
            Dvar_GetInt("r_filmicMotionBlurPerObject")));
    }
    if (std::getenv("NEXO_QA_ALL_CAMERAS")) {
        // Each seat pans alone, then all pan in opposing directions. Apply
        // guest yaw at the command source so prediction, sound and FX agree.
        unsigned moving=0;
        if (age>=26000 && age<49500 && dt<245) {
            const unsigned cycle=(age-26000)/4000;
            for(int i=0;i<N4_Count();++i) if(cycle>=4 || cycle==unsigned(i)) {
                if (dt) moving|=1u<<i;
                const float amount=float(dt)*(i&1?-.048f:.054f);
                if(i) CL_TestGuestPan(i,amount);
                else clients[0].viewangles[1]+=amount;
            }
        }
        NexoCameraQA::panning.store(moving,std::memory_order_relaxed);
        static bool shot=false;
        if(age>51500 && !shot){
            BO1_Trace(va("QA still frame seats=%d AA=%d MSAA=%d",N4_Count(),Dvar_GetInt("r_smaa"),Dvar_GetInt("r_aaSamples")));
            BO1_CaptureMenu("aa_still");shot=true;
        }
    } else if ((stage==1||stage==3||stage==4||stage==5) && dt<150)
        clients[0].viewangles[1]+=float(dt)*.14f;
    if(std::getenv("NEXO_QA_SHOTS")){
        static unsigned count=0;
        const unsigned times[]={15600,16200,20700,21300,27800,28500,36700,37400};
        if(count<ARRAY_COUNT(times) && age>=times[count]){
            Cbuf_AddText(0,count%2?"-attack\n":"+attack\n");
            ++count;
        }
    }
    static int captured=-1;
    if (captured!=phase && ((stage==1&&age>10100) || (stage==3&&age>22600) || (stage==4&&age>31300))) {
        captured=phase;
        BO1_CaptureMenu(phase==1?"motion_pan":phase==3?"motion_off":"motion_high");
    }
}
