// Isolated background menu regression. Requires BO1_N4_QA, the LAN MP
// scenario and NEXO_QA_PLAYERCARD. Uses only the test profile and menus.
if(Named(test,"mp") && std::getenv("NEXO_QA_PLAYERCARD")){
    const bool verify=std::getenv("NEXO_CARD_VERIFY")!=nullptr;
    char trace[160];
    std::snprintf(trace,sizeof trace,"QA card step=%d menu=%s",int(step),name);
    BO1_Trace(trace);
    const bool paint=std::getenv("NEXO_QA_FACE_PAINT")!=nullptr;
    // Isolated, read-only tour of the native panels. Do not edit an
    // emblem or make a purchase just to verify these layouts.
    if(step==2 && std::getenv("NEXO_QA_HISTORY")){
        static const char *const panels[]={"menu_playercard_self","menu_cr_career_personal_bests",
            "menu_cr_weapons_accuracy","menu_cr_killstreaks_called"};
        static int page=0, age=0;
        constexpr int count=int(sizeof(panels)/sizeof(*panels));
        if(page==count){
            BO1_Trace("PASS Playercard and Combat Record layouts captured");
            Cbuf_AddText(0,"quit\n");return;
        }
        const auto *id=panels[page];
        if(++age<3)return;
        if(!Named(name,id)){N4_TestFailure("wrong Combat Record page");return;}
        if(age==3){
            BO1_CaptureMenu(id);
            if(std::getenv("NEXO_QA_HISTORY_RECTS")){
                BO1_Trace(va("History %s origin=%.3f,%.3f",id,menu->window.rect.x,menu->window.rect.y));
                for(int i=0;i<menu->itemCount;++i){
                    const auto *part=menu->items[i];
                    if(!part)continue;
                    const auto &w=part->window;
                    const auto &r=w.rect;
                    const auto *exp=part->rectExpData;
                    BO1_Trace(va("History %d t=%d a=%d,%d xywh=%.2f,%.2f,%.2f,%.2f exp=%d,%d %s %s",
                        i,int(part->type),int(r.horzAlign),int(r.vertAlign),r.x,r.y,r.w,r.h,
                        exp&&exp->rectXExp.filename?int(exp->rectXExp.line):0,
                        exp&&exp->rectWExp.filename?int(exp->rectWExp.line):0,
                        w.name?w.name:"-",w.group?w.group:"-"));
                }
            }
            return;
        }
        Menus_CloseImmediateByName(0,dc,id);
        ++page;age=0;
        if(page<count && !Menus_OpenByName(0,dc,panels[page]))N4_TestFailure("missing Combat Record page");
        return;
    }
    if(step==1 && paint)step=8;
    if(step==0){
        if(!Named(name,"main_text") || !action(guestButton,nullptr))return;
        if(bo1pad::Party::page==bo1pad::Party::Page::Local)bo1pad::Party::key(K_ENTER,1);
    } else if(step==1 || step==5) {
        if(step==1){
            BO1_Trace(va("QA room active=%d profile=%d",int(bo1pad::room.active),int(BO1_EditorProfileIndex())));
            if(verify && (!BO1_TestCard(0,false) || !BO1_TestCard(1,true)))N4_TestFailure("cards lost on restart");
            static bool captured=false;
            if(!captured){BO1_CaptureMenu("roster");captured=true;return;}
            if(!bo1pad::openPlayercard(0))N4_TestFailure("missing card row entry");
            ++step;return;
        }
        if(!Menus_OpenByName(0,dc,"menu_playercard_self"))N4_TestFailure("missing playercard menu");
    } else if(step==2 || step==6) {
        static int visible=0;
        if(++visible%3==1)return;
        if(visible%3==2){BO1_CaptureMenu(step==2?"self":"selfagain");return;}
        if(!Named(name,"menu_playercard_self")) N4_TestFailure("own card not active");
        if(!action(nullptr,"emblemgetprofile"))N4_TestFailure("no emblems");
    } else if(step==3 || step==7) {
        static int delay=0;
        if(step==3 && !verify && delay==4){
            if(!Named(name,"emblem_confirm")){N4_TestFailure("missing native save prompt");return;}
            if(!action(nullptr,"emblemsetprofile")){N4_TestFailure("missing confirm action");return;}
            ++delay;return;
        }
        if(step==3 && !verify && delay==5){
            if(!BO1_TestCard(0,false))N4_TestFailure("native save lost");
            ++step;delay=0;return;
        }
        if(!Named(name,"emblem_edit")){N4_TestFailure("editor not active");return;}
        if(++delay==1)return;
        if(delay==2){
            if(UI_EmblemIsModified(0))N4_TestFailure("unexpected change after load");
            if(!verify && step==3){
                if(BO1_TestCard(0,false)){UI_EmblemClearAll_f();UI_EmblemSetProfile_f();}
                const int first=bo1pad::records::chosen[0];
                bo1pad::records::chosen[0]=1;
                if(BO1_EditorProfileIndex()!=1)N4_TestFailure("profile switch failed");
                UI_EmblemClearAll_f();
                char other[]="emblemSelect 0; emblemIcon 1; emblemSelectBackground 1";
                Cbuf_ExecuteBufferUI(0,0,menu->items[0],other);
                BO1_SetCardClan("TWO");
                UI_EmblemSetProfile_f();
                bo1pad::records::chosen[0]=first;
                if(!BO1_TestCard(1,true))N4_TestFailure("secondary card not committed");
                UI_EmblemGetProfile_f();
                UI_EmblemClearAll_f();
                char script[]="emblemSelect 0; emblemIcon 0; emblemToggleFlip; emblemToggleOutline; emblemRotate 15; emblemMove -0.125 0; emblemScale -0.25 -0.25; emblemSelect 1; emblemIcon 1; emblemPalette 4; emblemScale -1 -1; emblemMove 0.25 0.25; emblemSelectBackground 2; emblemSelect 0";
                Cbuf_ExecuteBufferUI(0,0,menu->items[0],script);
                BO1_SetCardClan("ONE");
                if(BO1_CardStyle()!=2)BO1_SetCardStyle(2);
                if(!UI_EmblemIsModified(0)) N4_TestFailure("emblem edit lost");
            }
            return;
        }
        if(delay==3){BO1_CaptureMenu(step==3?"editor":"editoragain");return;}
        if(step==3 && !verify){back();return;}
        if(UI_EmblemIsModified(0)) N4_TestFailure("dirty after loading");
        UI_EmblemClearAll_f();
        if(!UI_EmblemIsModified(0))N4_TestFailure("expected unsaved change");
        UI_EmblemGetProfile_f();
        if(UI_EmblemIsModified(0) || !BO1_TestCard(0,false))N4_TestFailure("discard changed card");
        Menus_CloseImmediateByName(0,dc,"emblem_edit");
        delay=0;
    } else if(step==8) {
        if(!action(nullptr,"open cac_main"))N4_TestFailure("no class menu");
    } else if(step==11) {
        if(!Named(name,"cac_main")) N4_TestFailure("classes not active");
        BO1_CaptureMenu("classes");
    } else if(step==12) {
        int found=0;
        for(int i=0;i<menu->itemCount;++i){
            auto *it=menu->items[i];
            if(HasAction(it,"openimmediate menu_cac_custom") && ++found==3){
                if(!Item_SetFocus(0,dc,it,dc->cursor.x,dc->cursor.y))N4_TestFailure("class focus");
                break;
            }
        }
        if(found<3)N4_TestFailure("classes missing");
    } else if(step==15){
        BO1_CaptureMenu("class3");
    } else if(step==16){
        UI_KeyEvent(0,K_ENTER,1);UI_KeyEvent(0,K_ENTER,0);
    } else if(step==20){
        if(!Named(name,"menu_cac_custom")){N4_TestFailure("class editor not active");return;}
        static int change=0;
        if(!change++){
            BO1_CaptureMenu("classedit");
            return;
        }
        if(paint){
            static int priceBefore,paintBefore;
            auto equipped=[](){
                const char *path[]={"cacLoadouts",Dvar_GetString("ui_custom_name"),"facepaintpattern"};
                return int(LiveStats_GetDDLIntStat(0,path,3));
            };
            if(change==2){
                priceBefore=LiveStats_GetCurrency(0);paintBefore=equipped();
                for(int i=0;i<menu->itemCount;i++){
                    auto *it=menu->items[i];
                    if(!HasAction(it,"facepaintpattern"))continue;
                    Item_SetFocus(0,dc,it,dc->cursor.x,dc->cursor.y);
                    if(getenv("NEXO_QA_FACE_LOCKED")){
                        if(Window_HasFocus(0,&it->window))N4_TestFailure("paint focus on locked account");
                        else BO1_Trace("Face paint gate PASS");
                        Cbuf_AddText(0,"quit\n");return;
                    }
                    if(!Window_HasFocus(0,&it->window))N4_TestFailure("paint focus");
                    UI_KeyEvent(0,K_ENTER,1);UI_KeyEvent(0,K_ENTER,0);
                    return;
                }
                N4_TestFailure("face paint dropdown");
                return;
            }
            if(change==4 || change==7 || change==10){
                const auto item=sharedUiInfo.itemIndex;
                BO1_Trace(va("Face paint row=%i item=%i pattern=%i",sharedUiInfo.itemNum,item,
                    unsigned(item)<256 && BG_UnlockablesIsItemValidNotNull(item) &&
                    BG_UnlockablesGetItemLoadoutSlot(item)==LOADOUTSLOT_FACEPAINT_PATTERN ?
                    BG_UnlockablesGetFaceCamoNumFromItemIndex(item):0));
                BO1_CaptureMenu(change==4?"face0":change==7?"face1":"face2");
            }
            if(change==5 || change==8){UI_KeyEvent(0,K_DOWNARROW,1);UI_KeyEvent(0,K_DOWNARROW,0);}
            if(change==11){
                const auto x=ScrPlace_ApplyX(&scrPlaceView[0],-160,2);
                const auto y=ScrPlace_ApplyY(&scrPlaceView[0],-51,2);
                UI_MouseEvent(0,int(x),int(y));
            }
            if(change==14 || change==17){
                BO1_Trace(va("Face paint %s row=%i item=%i",change==14?"hover":"dpad",sharedUiInfo.itemNum,sharedUiInfo.itemIndex));
                if(sharedUiInfo.itemNum!=(change==14?3:4) || equipped()!=paintBefore ||
                   priceBefore!=LiveStats_GetCurrency(0)){
                    N4_TestFailure("Face paint navigation changed purchase, loadout or focus");return;
                }
                BO1_CaptureMenu(change==14?"hover":"pad");
            }
            if(change==15){UI_KeyEvent(0,K_DPAD_DOWN,1);UI_KeyEvent(0,K_DPAD_DOWN,0);}
            if(change==18){Cbuf_AddText(0,"quit\n");}
            return;
        }
        if(change==2){
            for(int i=0;i<menu->itemCount;++i){
                auto *it=menu->items[i];
                if(!Named(it->window.name,"cac_faction_button"))continue;
                Item_SetFocus(0,dc,it,dc->cursor.x,dc->cursor.y);
                UI_KeyEvent(0,K_RIGHTARROW,1);
                UI_KeyEvent(0,K_RIGHTARROW,0);
                break;
            }
            return;
        }
        if(change<5)return;
        BO1_CaptureMenu("faction");
    } else if(step==21){
        Menus_CloseImmediateByName(0,dc,"menu_cac_custom");
    } else if(step>=22 && step<40){
        const char *panels[]={"menu_playercards_clantag","menu_playercard_challenges","menu_cr_career_summary","menu_playercards_lb","menu_fileshare_myshare","menu_fileshare_myrecentgames"};
        auto *panel=panels[(step-22)/3];
        switch((step-22)%3){
            case 0: Menus_OpenByName(0,dc,"menu_playercard_self");break;
            case 1: if(!action(nullptr,panel))N4_TestFailure("missing subpanel"); break;
            case 2:
                if(step==24){
                    static int checked=0;
                    if(++checked==1){BO1_CaptureMenu("card_clan");return;}
                    if(checked==2){UI_KeyEvent(0,K_ENTER,1);UI_KeyEvent(0,K_ENTER,0);return;}
                    if(checked==3){BO1_CaptureMenu("clan_entry");return;}
                    if(checked==4){
                        if(!Named(name,"pc_editclantag") || !Named(Dvar_GetString("ui_clantag_new"),"ONE"))
                            N4_TestFailure("clan text did not match profile");
                        if(!action(nullptr,"setclanname"))N4_TestFailure("native clan confirm missing");
                        return;
                    }
                    if(!BO1_TestCard(0,false))N4_TestFailure("native clan confirmation");
                }
                if(step==30){
                    // The summary alone missed the transition that reads the
                    // favorite weapon, including when all time-used stats are 0.
                    static int phase=0;
                    if(phase==0){
                        if(!Named(name,panel))N4_TestFailure("Combat Record summary");
                        if(!Menus_FindByName(dc,"menu_cr_weapons_favorite_weapon"))
                            N4_TestFailure("favorite weapon unavailable");
                        Menus_OpenByName(0,dc,"menu_cr_weapons_favorite_weapon");
                        phase=1;
                        return;
                    }
                    if(phase==1){
                        if(!Named(name,"menu_cr_weapons_favorite_weapon"))
                            N4_TestFailure("favorite weapon menu");
                        if(sharedUiInfo.clanTagFeature!=11)N4_TestFailure("favorite weapon rows");
                        // Capture after the native page transition, not the first paint.
                        static int settle=0;
                        if(++settle<3)return;
                        BO1_CaptureMenu("combat_favorite");
                        phase=2;
                        return;
                    }
                    if(phase==2){
                        // Exercise the same native command used by the tabs.
                        // Restore the visible page before the next paint.
                        const auto update=[](int view){
                            Dvar_SetIntByName("ui_combatCurrView",view);
                            LiveCombatRecord_CombatRecordViewUpdateCmd();
                            if(Dvar_GetInt("ui_combatCurrViewNum")!=view ||
                               sharedUiInfo.clanTagFeature<0 || sharedUiInfo.clanTagFeature>256)
                                N4_TestFailure("Combat Record view outside bounds");
                        };
                        // Same arguments as the failing row. Compare with a
                        // separate read of the profile even when time used is zero.
                        ddlState_t stat{};
                        // MoveToPath treats "stats" as another numeric index
                        // after "12". Use the fixed, complete native path.
                        if(!DDL_MoveTo(LiveStats_GetRootDDLState(),&stat,5,
                                       "ItemStats","12","stats","TIMEUSED","statValue") ||
                           !stat.member || !DDL_IsStateReadyForIO(&stat))
                            N4_TestFailure("missing item time stat");
                        const int expected=static_cast<int>(LiveStats_GetDDLIntStat(0,&stat));
                        const auto unused=static_cast<playerStatsKeyIndex_t>(-1);
                        LiveCombatRecord_BuildSortedItem(0,TIME_SPENT_USING_ITEM,false,0,12,
                                                         MP_PLAYERSTATSKEY_TIMEUSED,unused);
                        if(LiveCombatRecord_GetSortedItemData(0,false,ITEM_INDEX)!=12 ||
                           LiveCombatRecord_GetSortedItemData(0,false,PARAM1)!=expected)
                            N4_TestFailure("item stat lookup disagrees with profile");
                        LiveCombatRecord_BuildSortedItem(0,TIME_SPENT_USING_ITEM,false,0,12,
                                                         MP_PLAYERSTATSKEY_COUNT,unused);
                        if(LiveCombatRecord_GetSortedItemData(0,false,PARAM1)!=0)
                            N4_TestFailure("invalid key reused previous stat");
                        for(int view=0;view<22;++view)update(view);
                        update(3);
                        if(sharedUiInfo.clanTagFeature!=11 ||
                           LiveCombatRecord_GetSortedItemData(0,false,ITEM_INDEX)<=0)
                            N4_TestFailure("favorite weapon identity lost");
                        BO1_Trace("PASS Combat Record favorite weapon and 22 view commands");
                        Menus_CloseImmediateByName(0,dc,"menu_cr_weapons_favorite_weapon");
                        phase=3;
                        return;
                    }
                    if(!Named(name,panel)){
                        Menus_OpenByName(0,dc,panel);
                        if(++phase>4)N4_TestFailure("Combat Record summary return");
                        return;
                    }
                }
                if(!Named(name,panel))N4_TestFailure("wrong card panel");Menus_CloseImmediateByName(0,dc,panel);break;
        }
    } else if(step==40) {
        BO1_Trace("PASS playercard and classes");
        Cbuf_AddText(0,"quit\n");
    }
    ++step;
    return;
}
