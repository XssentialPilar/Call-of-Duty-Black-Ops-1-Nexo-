// Exercise a real settings button and the same keyboard callback used by a player.
// The QA path is run only with a disposable local home and never writes a name.
if(N4_BackgroundTest() && std::getenv("NEXO_QA_PLAYER")){
    using namespace bo1pad;
    static int check=0;
    auto pressPlayer=[](int k){UI_KeyEvent(0,k,1);UI_KeyEvent(0,k,0);};
    if(check==0){
        int matches=0;
        itemDef_s *entry=nullptr;
        for(int i=0;i<menu->itemCount;i++)if(Named(menu->items[i]->window.name,"bo1_player")){
            entry=menu->items[i];++matches;
        }
        if(matches!=1){N4_TestFailure("Player row missing or duplicated");return;}
        Item_SetFocus(0,dc,entry,dc->cursor.x,dc->cursor.y);
        if(!Window_HasFocus(0,&entry->window)){N4_TestFailure("Player focus");return;}
        pressPlayer(K_ENTER);
        if(!PlayerPage::active()){N4_TestFailure("Player open");return;}
        ++check;return;
    }
    if(check==1){
        if(!PlayerPage::active()){N4_TestFailure("Player menu lost focus");return;}
        BO1_CaptureMenu("player");
        ++check;return;
    }
    if(check==2){
#ifdef KISAK_MP
        static int replayStep=0;
        if(!replayStep){
            pressPlayer(K_UPARROW);
            if(PlayerPage::cursor!=5 || PlayerPage::replaySetting()<0 || PlayerPage::locked()){
                N4_TestFailure("Player local replay row");return;
            }
            ++replayStep;return;
        }
        if(replayStep==1){
            BO1_CaptureMenu("player_replays");
            ++replayStep;return;
        }
        const int before=PlayerPage::replaySetting();
        pressPlayer(K_DPAD_RIGHT);
        const int after=PlayerPage::replaySetting();
        pressPlayer(K_LEFTARROW);
        if(after!=1-before || PlayerPage::replaySetting()!=before){
            N4_TestFailure("Player local replay toggle");return;
        }
        pressPlayer(K_DPAD_DOWN);
        if(PlayerPage::cursor!=0){N4_TestFailure("Player replay wrap");return;}
        BO1_Trace("Player replays PASS");
#endif
        const int id=PlayerPage::id;
        pressPlayer(K_RIGHTARROW);
        if(PlayerPage::id!=(id+1)%8){N4_TestFailure("Player right arrow");return;}
        pressPlayer(K_DPAD_LEFT);
        if(PlayerPage::id!=id){N4_TestFailure("Player pad left");return;}
        pressPlayer(K_DOWNARROW);pressPlayer(K_ENTER);
        if(!Party::Osk::edit.localProfile){N4_TestFailure("Player keyboard");return;}
        ++check;return;
    }
    if(check==3){
        BO1_CaptureMenu("player_name");++check;return;
    }
    if(check==4){
        Party::finishInput(false);
        if(!PlayerPage::active() || Party::Osk::edit.localProfile){N4_TestFailure("Player cancel name");return;}
        pressPlayer(K_ESCAPE);
        if(PlayerPage::active() || Menu_GetFocused(dc)!=menu){N4_TestFailure("Player return");return;}
        itemDef_s *entry=nullptr;
        for(int i=0;i<menu->itemCount;i++)if(Named(menu->items[i]->window.name,"bo1_player"))entry=menu->items[i];
        if(!entry){N4_TestFailure("Player detached");return;}
        auto r=entry->window.rect;
        ScrPlace_ApplyRect(&scrPlaceView[0],&r.x,&r.y,&r.w,&r.h,r.horzAlign,r.vertAlign);
        UI_MouseEvent(0,int(r.x+r.w*.5f),int(r.y+r.h*.5f));
        mouse(K_MOUSE1);
        if(!PlayerPage::active()){N4_TestFailure("Player mouse");return;}
        pressPlayer(K_BUTTON_B);
        if(PlayerPage::active()){N4_TestFailure("Player pad back");return;}
        BO1_Trace("Player page PASS");
        ++check;return;
    }
    if(check>=5 && check<=10){
        itemDef_s *player=nullptr,*gamepad=nullptr,*layout=nullptr,*defaults=nullptr;
        for(int i=0;i<menu->itemCount;++i){
            auto *it=menu->items[i];
            if(!it || it->type!=3)continue;
            auto **slot=Named(it->window.name,"bo1_player")?&player:
                Named(it->window.name,"bo1_pad_layout")?&layout:
                HasAction(it,"open options_gamepad ;")?&gamepad:
                HasAction(it,"open options_control_defaults ;")?&defaults:nullptr;
            if(!slot)continue;
            if(*slot){N4_TestFailure("Duplicate settings or controls row");return;}
            *slot=it;
        }
        if(check==5 || check==10){
            if(!Named(name,"options_new_pc") || !player || layout || gamepad){
                N4_TestFailure("Settings tab content");return;
            }
            if(check==5){
                if(!action(nullptr,"open options_controls_new_pc ;")){N4_TestFailure("Controls tab");return;}
            }else BO1_Trace("Controller rows PASS");
            ++check;return;
        }
        if(!Named(name,check==9?"options_gamepad":"options_controls_new_pc") ||
           player || !gamepad || !layout || !defaults){N4_TestFailure("Controls tab content");return;}
        const auto &a=gamepad->window.rectClient,&b=layout->window.rectClient,&c=defaults->window.rectClient;
        if(b.x!=a.x || b.w!=a.w || b.h!=a.h || b.y!=a.y+a.h+2.f || b.y+b.h>c.y){
            N4_TestFailure("Controller layout geometry");return;
        }
        // The MP renderer can capture the next submitted frame. Keep the
        // current screen unchanged until the screenshot is complete.
        static int captured=0;
        if(check>=7 && captured!=check){
            if(check==7 && !guideOpen){N4_TestFailure("Controller layout closed early");return;}
            BO1_CaptureMenu(check==7?"controller_layout":check==8?"controller_rows":"controller_gamepad");
            captured=check;
            return;
        }
        if(check==6){
            auto r=layout->window.rect;
            ScrPlace_ApplyRect(&scrPlaceView[0],&r.x,&r.y,&r.w,&r.h,r.horzAlign,r.vertAlign);
            UI_MouseEvent(0,int(r.x+r.w*.5f),int(r.y+r.h*.5f));
            mouse(K_MOUSE1);
            if(!guideOpen){N4_TestFailure("Controller layout mouse");return;}
        }else if(check==7){
            if(!guideOpen){N4_TestFailure("Controller layout closed early");return;}
            pressPlayer(K_BUTTON_B);
            if(guideOpen || Menu_GetFocused(dc)!=menu){N4_TestFailure("Controller layout return");return;}
            Item_SetFocus(0,dc,layout,dc->cursor.x,dc->cursor.y);
            pressPlayer(K_ENTER);
            if(!guideOpen){N4_TestFailure("Controller layout enter");return;}
            pressPlayer(K_ESCAPE);
            Item_SetFocus(0,dc,gamepad,dc->cursor.x,dc->cursor.y);
            if(!Window_HasFocus(0,&gamepad->window)){N4_TestFailure("Gamepad focus");return;}
        }else if(check==8){
            pressPlayer(K_BUTTON_A);
            auto *pad=Menu_GetFocused(dc);
            if(!pad || !Named(pad->window.name,"options_gamepad")){N4_TestFailure("Gamepad A");return;}
        }else{
            if(!action(nullptr,"open options_new_pc ;")){N4_TestFailure("Settings tab return");return;}
        }
        ++check;return;
    }
}
