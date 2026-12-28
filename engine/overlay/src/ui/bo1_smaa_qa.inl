// Drive the retail AA list and its confirmation dialog in the isolated QA profile.
if(std::getenv("NEXO_QA_SMAA")){
    static int phase=0, mode=0;
    static const int savedMode=Dvar_GetInt("r_filmicMotionBlur");
    static const int before=Dvar_GetInt("r_smaa");
    static const float original=float(Dvar_GetFloat("r_smaaSharpness"));
    if(phase==4 || phase==6 || phase==8 || phase==10){
        if(!Named(name,"vid_restart_popmenu")){N4_TestFailure("missing AA Apply dialog");return;}
        if(phase==4)mouse(K_ESCAPE);
        else if(!action(nullptr,"exec ui/options_graphics_set.cfg")){N4_TestFailure("AA Apply action");return;}
        ++phase;return;
    }
    if(!Named(name,"options_graphics")){N4_TestFailure("SMAA graphics page");return;}
    itemDef_s *choice=nullptr,*sharp=nullptr,*aspect=nullptr;
    int selectable=0;
    for(int i=0;i<menu->itemCount;++i){
        auto *item=menu->items[i];
        if(Named(item->dvar,"r_smaa")){N4_TestFailure("duplicate SMAA selector");return;}
        if(Named(item->dvar,"ui_r_aasamples") && item->window.name && Item_IsVisible(0,0,item)){
            choice=item;++selectable;
        }
        if(Named(item->dvar,"ui_r_aspectratio") && item->window.name)aspect=item;
        if(Named(item->dvar,"ui_smaaSharpness"))sharp=item;
    }
    if(selectable!=1 || !sharp || !aspect){N4_TestFailure("SMAA native controls");return;}
    auto setFocus=[&](itemDef_s *it){
        return Window_HasFocus(0,&it->window) || Item_SetFocus(0,dc,it,dc->cursor.x,dc->cursor.y);
    };
    if(!phase && std::getenv("NEXO_QA_FILMIC")){
        static int stage=0;
        static const int savedQuality=Dvar_GetInt("r_filmicMotionBlurQuality");
        static const float savedStrength=float(Dvar_GetFloat("r_filmicMotionBlurStrength"));
        itemDef_s *toggle=nullptr,*amount=nullptr;
        int total=0;
        for(int i=0;i<menu->itemCount;++i){
            auto *it=menu->items[i];
            if(Named(it->dvar,"r_filmicMotionBlur")){toggle=it;++total;}
            if(Named(it->dvar,"r_filmicMotionBlurStrength")){amount=it;++total;}
        }
        if(total!=2 || !toggle || !amount ||
           toggle->type!=10 || amount->type!=8 ||
           !Dvar_FindVar(toggle->dvar) || !Dvar_FindVar("r_filmicMotionBlurQuality") || !Dvar_FindVar(amount->dvar)){
            N4_TestFailure("Filmic native controls");return;
        }
        if(stage==0){
            Dvar_SetIntByName(toggle->dvar,0);
            if(!setFocus(toggle) || Item_IsVisible(0,0,amount)){
                N4_TestFailure("Filmic off visibility");return;
            }
            for(int n:{1,2,3,0,1,2}){
                mouse(K_RIGHTARROW);
                if(Item_Multi_FindDvarByValue(toggle)!=n ||
                   (n && Dvar_GetInt("r_filmicMotionBlurQuality")!=n-1) ||
                   !!Item_IsVisible(0,0,amount)!=(n!=0)){
                    N4_TestFailure("Filmic quality cycle");return;
                }
            }
            if(!setFocus(amount)){N4_TestFailure("Filmic slider focus");return;}
            Dvar_SetFloatByName(amount->dvar,1.f);
            mouse(K_RIGHTARROW);
            if(Dvar_GetFloat(amount->dvar)<1.09 || Dvar_GetFloat(amount->dvar)>1.11){
                N4_TestFailure("Filmic slider input");return;
            }
            ++stage;return;
        }
        if(stage==1){
            BO1_CaptureMenu("filmic_strength");
            ++stage;return;
        }
        if(stage==2){
            const char *a=Key_GetBinding(0,K_F11,0),*b=Key_GetBinding(0,K_F11,1);
            if((a && *a) || (b && *b))BO1_Trace("Filmic F11 reserved by binding");
            else{
                const auto stamp=Sys_Milliseconds();
                CL_KeyEvent(0,K_F11,1,stamp);CL_KeyEvent(0,K_F11,1,stamp);
                CL_KeyEvent(0,K_F11,0,stamp);
                if(Dvar_GetInt(toggle->dvar) || !Window_HasFocus(0,&toggle->window) ||
                   Item_IsVisible(0,0,amount)){
                    N4_TestFailure("Filmic F11 repeat or focus");return;
                }
                mouse(K_F11);
                if(!Dvar_GetInt(toggle->dvar)){N4_TestFailure("Filmic F11 restore");return;}
            }
            Dvar_SetIntByName(toggle->dvar,1);
            Dvar_SetIntByName("r_filmicMotionBlurQuality",savedQuality);
            Dvar_SetFloatByName(amount->dvar,savedStrength);
            BO1_Trace("Filmic settings PASS");
            ++stage;
        }
    }
    auto *list=choice->typeData.textDef->textTypeData.focusItemDef->focusTypeData.multi;
    const int cap=Dvar_GetInt("r_smaaMax"), stock=list->count-cap;
    if(cap!=4 || (stock!=4 && stock!=5)){N4_TestFailure("AA sample lists");return;}
    if(!phase){
        Dvar_SetFromStringByName(choice->dvar,va("1"));
        Dvar_SetIntByName("ui_smaa",0);
        if(!setFocus(choice)){N4_TestFailure("SMAA focus");return;}
        phase=1;return;
    }
    if(phase==9 || phase==11){
        const int samples=phase==9?2:1;
        BO1_Trace(va("AA roundtrip mode=%d samples=%d",Dvar_GetInt("r_smaa"),Dvar_GetInt("r_aaSamples")));
        if(Dvar_GetInt("r_smaa") || Dvar_GetInt("r_aaSamples")!=samples ||
           Dvar_GetInt(choice->dvar)!=samples || Item_IsVisible(0,0,sharp)){
            N4_TestFailure("AA MSAA to Off");return;
        }
        if(phase==9){
            if(!setFocus(choice)){N4_TestFailure("AA Off focus");return;}
            mouse(K_LEFTARROW);
            if(!action(nullptr,"open vid_restart_popmenu")){N4_TestFailure("AA Off Apply");return;}
            ++phase;return;
        }
        Dvar_SetIntByName("r_filmicMotionBlur",savedMode);
        Dvar_SetIntByName("r_smaa",before);
        Dvar_SetFloatByName("r_smaaSharpness",original);
        BO1_Trace("SMAA settings PASS");
        Cbuf_AddText(0,"quit\n");step=102;return;
    }
    if(phase==7){
        BO1_Trace(va("AA commit mode=%d sharp=%.2f samples=%d",Dvar_GetInt("r_smaa"),Dvar_GetFloat("r_smaaSharpness"),Dvar_GetInt("r_aaSamples")));
        if(Dvar_GetInt("r_smaa")!=4 || Dvar_GetFloat("r_smaaSharpness")==original ||
           Dvar_GetInt("r_aaSamples")!=1){N4_TestFailure("SMAA commit");return;}
        if(!setFocus(choice)){N4_TestFailure("AA MSAA focus");return;}
        mouse(K_RIGHTARROW);mouse(K_RIGHTARROW);
        if(Dvar_GetInt(choice->dvar)!=2 || !action(nullptr,"open vid_restart_popmenu")){
            N4_TestFailure("AA MSAA Apply");return;
        }
        ++phase;return;
    }
    const int extra=1+int(Dvar_GetInt("r_filmicMotionBlur")!=0);
    const int expected=mode?stock+mode-1:0;
    const bool temporal=mode==2 || mode==4;
    BO1_Trace(va("AA stage=%d native=%s pending=%d samples=%d selected=%d",phase,Item_Multi_Setting(choice),
        Dvar_GetInt("ui_smaa"),Dvar_GetInt(choice->dvar),Item_Multi_FindDvarByValue(choice)));
    if(Dvar_GetInt("ui_smaa")!=mode || Item_Multi_FindDvarByValue(choice)!=expected ||
       Dvar_GetInt(choice->dvar)!=1 || Dvar_GetInt("r_smaa")!=before || Dvar_GetFloat("r_smaaSharpness")!=original ||
       !!Item_IsVisible(0,0,sharp)!=temporal || aspect->window.rectClient.y-choice->window.rectClient.y!=(extra==2?(temporal?66.f:53.f):(temporal?53.f:36.f))){
        N4_TestFailure("SMAA preview or row spacing");return;
    }
    if(phase==5){
        BO1_Trace("AA dialog cancel PASS");
        if(!action(nullptr,"open vid_restart_popmenu")){N4_TestFailure("AA reopen");return;}
        ++phase;return;
    }
    if(phase==1){
        const char *frames[]={"smaa_off","smaa_low","smaa_medium","smaa_high","smaa_ultra"};
        BO1_CaptureMenu(frames[mode]);
        BO1_Trace(va("SMAA QA mode=%d cap=%d slider=%d",mode,cap,int(temporal)));
        ++phase;return;
    }
    if(temporal){
        if(!setFocus(sharp)){N4_TestFailure("SMAA slider focus");return;}
        mouse(original>.5f?K_LEFTARROW:K_RIGHTARROW);
        if(Dvar_GetFloat("ui_smaaSharpness")==original){N4_TestFailure("SMAA slider input");return;}
        if(mode<cap)Dvar_SetFloatByName("ui_smaaSharpness",original);
    }
    if(!setFocus(choice)){N4_TestFailure("SMAA focus after slider");return;}
    if(!mode){
        for(int i=1;i<stock;++i){
            mouse(K_RIGHTARROW);
            if(Dvar_GetInt(choice->dvar)!=int(list->dvarValue[i]) || Dvar_GetInt("ui_smaa")){
                N4_TestFailure("MSAA cycle");return;
            }
        }
        BO1_Trace(va("AA stock PASS count=%d",stock));
    }
    mouse(K_RIGHTARROW);
    if(mode<cap){++mode;phase=1;return;}
    if(Dvar_GetInt("ui_smaa") || Dvar_GetInt(choice->dvar)!=1){N4_TestFailure("AA wrap");return;}
    mouse(K_LEFTARROW);
    if(!action(nullptr,"open vid_restart_popmenu")){N4_TestFailure("AA Apply");return;}
    phase=4;return;
}
