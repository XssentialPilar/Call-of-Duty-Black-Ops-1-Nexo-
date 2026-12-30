// Exercise the engine's own menu draw and current translation, without
// pushing game actions onto the stack. Record gated and empty pages too.
if(NexoMenuProbe::active && dc==NexoMenuProbe::owner && !localClientNum && !dc->contextIndex && NexoMenuProbe::index<30){
    using namespace NexoMenuProbe;
    const int idx=NexoMenuProbe::index;
    const auto *id=pages[idx];
    auto *page=Menus_FindByName(dc,id);
    if(!page){
        BO1_Trace(va("Probe skip %d %s count=%d",locales[locale],id,dc->menuCount));
        frames=0;
        ++NexoMenuProbe::index;
    }
    else {
        if(!frames) BO1_Trace(va("Probe begin %d %s",locales[locale],id));
        const int flags=page->window.dynamicFlags[0];
        const auto blur=dc->blurRadiusOut;
        const auto sound=page->soundName;
        page->soundName=nullptr;
        Window_SetDynamicFlags(0,&page->window,4);
        painting=true;texts=0;
        const bool painted=Menu_Paint(0,dc,scrPlaceStackPtr,page,(const ScreenPlacement*)0xFFFFFFFF);
        // The screenshot viewer hides all controls until a file is
        // available. Exercise its two static mouse hints independently
        // without opening a user's file or simulating a network request.
        const int liveTexts=texts;
        if(painted && !liveTexts && !std::strcmp(id,"menu_screenshot")){
            for(int n=0;n<page->itemCount;++n){
                auto *hint=page->items[n];
                if(!hint || hint->type!=1)continue;
                auto *td=Item_GetTextDef(hint);
                if(!td || !td->text || td->textExpData ||
                   (std::strcmp(td->text,"@PATCH_SCREENSHOT_PAN") &&
                    std::strcmp(td->text,"@PATCH_SCREENSHOT_ZOOM")))continue;
                const auto rect=td->textRect[0];
                Item_Text_Paint(0,dc,hint);
                td->textRect[0]=rect;
            }
            if(frames==2)BO1_Trace(va("Probe hints %d %s count=%d",locales[locale],id,texts));
        }
        painting=false;
        page->soundName=sound;
        page->window.dynamicFlags[0]=flags;
        dc->blurRadiusOut=blur;
        ++frames;
        const bool calibrationOnly=NexoMenuProbe::safeArea() && std::getenv("NEXO_QA_CALIBRATION_ONLY");
#ifdef KISAK_SP
        const bool withDialogue=NexoMenuProbe::safeArea() && NexoMenuProbe::subtitle>=0;
        if(withDialogue && frames==1 && !calibrationOnly){
            const char *cue=LocalLanguage::lookup("VIDSUBTITLES_ZOMBIE_THEATER_A_VIDEO13",true);
            if(cue && *cue){
                Con_ClearNotify(0);
                CL_ConsolePrint(0,4,cue,4000,520,0);
            }
        }
#else
        const bool withDialogue=false;
#endif
        if(frames==(withDialogue?25:3)){
            BO1_Trace(va("Probe result %d %s painted=%d items=%d texts=%d",locales[locale],id,
                         int(painted),page->itemCount,liveTexts));
            if(painted && (texts || locale==0 || std::getenv("NEXO_QA_ALL_SHOTS"))){
                auto &tag=photo[locale][idx];
                sprintf_s(tag,"probe-%02d-%s",locales[locale],id);
                BO1_CaptureMenu(tag);
            }
        }
        if(calibrationOnly){
            if(frames>=28){frames=0;NexoMenuProbe::index=30;}
        }else if(frames>=(withDialogue?28:5)){
#ifdef KISAK_SP
            if(withDialogue)Con_ClearNotify(0);
#endif
            frames=0;
            ++NexoMenuProbe::index;
        }
    }
}
