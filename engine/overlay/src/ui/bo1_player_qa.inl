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
        if(std::getenv("NEXO_QA_REVIVE")){
            // Only the isolated QA host should cycle the persisted menu selector.
            if(GetFileAttributesA("nexo-isolated-menu-test.flag")==INVALID_FILE_ATTRIBUTES)
                N4_TestFailure("Missing isolated menu root");
            static const int previous=LocalLanguage::current(LocalLanguage::Game);
            static int page=0,frame=0;
            static char tag[LocalLanguage::count+1][48]{};
            if(page>LocalLanguage::count)return;
            if(!frame){
                while(page<LocalLanguage::count && !LocalLanguage::selectable(LocalLanguage::Game,page))++page;
                const int next=page==LocalLanguage::count?previous:page;
                if(!BO1_ChooseMenuLanguage(LocalLanguage::Game,next))N4_TestFailure("Revive menu language");
                snprintf(tag[page],sizeof tag[page],"revive_%02d_%s",page,LocalLanguage::identifier(next));
            }
            if(++frame==4)BO1_CaptureMenu(tag[page]);
            if(frame==7){
                frame=0;
                if(++page>LocalLanguage::count){
                    BO1_Trace("PASS revive menu cycle");
                    Cbuf_AddText(0,"quit\n");
                }
            }
            return;
        }
        if(std::getenv("NEXO_QA_ACCENTS")){
            // Wait for the render thread to present before requesting exit.
            static int frames=0;
            if(++frames==2)BO1_CaptureMenu("accent_rows");
            if(frames==4)Cbuf_AddText(0,"quit\n");
            return;
        }
        BO1_CaptureMenu("player");
        check=std::getenv("NEXO_QA_OSK")?101:std::getenv("NEXO_QA_NUMBERS")?51:2;return;
    }
    if(check>=101 && check<=111){
        // Isolated keyboard test. The callback uses only a temporary name.
        // It does not call the preference writer or change any game stats.
        namespace keys=Party::Osk;
        switch(check++){
        case 101:
            if(PlayerPage::id || PlayerPage::locked())N4_TestFailure("Initial player");
            pressPlayer(K_DOWNARROW);pressPlayer(K_ENTER);
            if(!keys::edit.localProfile)N4_TestFailure("Name editor");
            break;
        case 102: BO1_CaptureMenu("keyboard_alias");break;
        case 103: keys::activate(keys::LanguageKey);break;
        case 104: BO1_CaptureMenu("keyboard_locales");break;
        case 105:
            keys::menu(keys::List::None);keys::all();
            if(!keys::replace("QA_Name7",8))N4_TestFailure("Name entry");
            PlayerPage::saveName=false;
            keys::activate(keys::Done);
            if(PlayerPage::notice!=PlayerPage::Notice::Temporary ||
               strcmp(CL_ControllerIndex_GetUsername(),"QA_Name7"))N4_TestFailure("Local alias dispatch");
            BO1_Trace("PASS temporary alias in Player and controller");
            break;
        case 106: BO1_CaptureMenu("keyboard_result");break;
        case 107:
            if(!Party::openInput(true,[](const char *){}))N4_TestFailure("Unicode editor");
            keys::language=keys::Language::Japanese;
            keys::activate(keys::Accents);
            break;
        case 108:
            for(int c:{0xf1,0x42f,0x65e5,0xac00}) BO1_KeyboardChar(NexoKeyboard::utf16|c);
            if(keys::length()!=10)N4_TestFailure("Keyboard scalar length");
            keys::activate(keys::Reveal);
            break;
        case 109: BO1_CaptureMenu("keyboard_unicode");break;
        case 110: Party::finishInput(false);break;
        case 111: BO1_Trace("PASS keyboard locale pages");Cbuf_AddText(0,"quit\n");break;
        }
        return;
    }
    if(check==51 || check==52){
        // This is the disposable menu view. Never pass synthetic values
        // to storage, stats, online or session code.
        static int previous=LocalLanguage::current(LocalLanguage::Game);
        static int page=0;
        static char tag[LocalLanguage::count][48]{};
        if(check==52){
            for(int j=0;j<PlayerPage::rows();++j){
                PlayerPage::SettingLine line(j);
                auto m=NexoArrows::measure(line.selection,line.valueSpace,line.scale);
                const float w=line.font?float(UI_TextWidth(line.caption,0,line.font,line.scale)):0.f;
                if(!line.font || w<.5f || m.h<1.f ||
                   line.begin+w+line.gap>line.end-m.w-2*m.h+.01f ||
                   !line.previous(line.end-m.w-1.5f*m.h) || line.previous(line.end-.5f*m.h)){
                    N4_TestFailure("Player columns or arrows");return;
                }
            }
            BO1_CaptureMenu(tag[page++]);check=51;return;
        }
        while(page<LocalLanguage::count && !LocalLanguage::bundled(page))++page;
        if(page==LocalLanguage::count){
            if(!BO1_ChooseMenuLanguage(LocalLanguage::Game,previous)){N4_TestFailure("Restore UI locale");return;}
            PlayerPage::open(menu,false);
            BO1_Trace("Player columns, arrow hit tests and numeric stress PASS");
            check=2;return;
        }
        if(!BO1_ChooseMenuLanguage(LocalLanguage::Game,page)){N4_TestFailure("Load UI locale");return;}
        snprintf(tag[page],sizeof tag[page],"numbers_%s",LocalLanguage::identifier(page));
#ifdef KISAK_MP
        PlayerPage::mpBalance=2147483647;PlayerPage::mpXP=4294967295u;PlayerPage::mpRank=50;
#endif
        for(int k=0;k<2;++k){
            PlayerPage::available[k]=true;
            auto &v=PlayerPage::stats[k][PlayerPage::id];
            v.sessions=v.bestScore=v.kills=v.assists=v.deaths=k?4294967295u:1234567890u;
        }
        check=52;return;
    }
    if(check==2){
#ifdef KISAK_MP
        static int replayStep=0;
        if(!replayStep){
            pressPlayer(K_UPARROW);
            const int wallet=LiveStats_GetCurrency(0),prestige=LiveStats_GetPrestige(0);
            const auto xp=LiveStats_GetXp(0);
            const bool previous=BG_UnlockablesHasFullAccess();
            if(PlayerPage::cursor!=6 || PlayerPage::locked()) {N4_TestFailure("MP unlock row");return;}
            pressPlayer(K_DPAD_RIGHT);
            if(previous==BG_UnlockablesHasFullAccess() || BG_UnlockablesAllItemsUnlocked()!=!previous ||
               BG_UnlockablesAllItemsFree()!=!previous){N4_TestFailure("MP unlock toggle");return;}
            pressPlayer(K_LEFTARROW);
            if(previous!=BG_UnlockablesHasFullAccess()){N4_TestFailure("MP unlock restore");return;}
            if(wallet!=LiveStats_GetCurrency(0) || xp!=LiveStats_GetXp(0) || prestige!=LiveStats_GetPrestige(0)){
                N4_TestFailure("MP unlock modified account");return;
            }
            int lockedCount=0;
            for(int item=1;item<256;++item)
                if(BG_UnlockablesIsItemValidNotNull(item) && BG_UnlockablesIsItemLocked(0,item))++lockedCount;
            BO1_Trace(va("MP unlock override PASS on=%d xp=%u prestige=%d cp=%d locked=%d",previous,xp,prestige,wallet,lockedCount));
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
        if(PlayerPage::cursor!=6){N4_TestFailure("Player unlock row");return;}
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
        itemDef_s *lang=nullptr;
        for(int i=0;i<menu->itemCount;++i){
            auto *it=menu->items[i];
            if(!it || !Named(it->window.name,"bo1_language"))continue;
            if(lang){N4_TestFailure("Duplicate language row");return;}
            lang=it;
        }
        if(std::getenv("NEXO_QA_NO_PROVIDER")){
            if(lang || LocalLanguage::enabled()){N4_TestFailure("Unexpected language provider");return;}
            for(int i=0;i<LocalLanguage::count;++i)
                for(auto k:{LocalLanguage::Game,LocalLanguage::Voice,LocalLanguage::Subtitle})
                    if(LocalLanguage::selectable(k,i)){N4_TestFailure("Unexpected selectable track");return;}
            if(LocalLanguage::mapLanguage("zombie_moon")){N4_TestFailure("Unexpected DLC");return;}
            BO1_CaptureMenu("no_provider");
            BO1_Trace("No provider PASS");
            check=5;return;
        }
        if(!lang || lang->window.rectClient.y!=entry->window.rectClient.y+19.f){N4_TestFailure("Language geometry");return;}
        Item_SetFocus(0,dc,lang,dc->cursor.x,dc->cursor.y);
        pressPlayer(K_BUTTON_A);
        if(!PlayerPage::active() || !PlayerPage::language){N4_TestFailure("Language open");return;}
        check=40;return;
    }
    if(check==40){
        BO1_CaptureMenu("language");check=42;return;
    }
    if(check==42){
        if(LocalLanguage::current(LocalLanguage::Game)==0 && !LocalLanguage::installed(LocalLanguage::Game,6)){
            pressPlayer(K_RIGHTARROW);
            if(LocalLanguage::selectable(LocalLanguage::Game,6) ||
               LocalLanguage::current(LocalLanguage::Game)!=LocalLanguage::latinAmerica ||
               !LocalLanguage::spanish() || strcmp(PlayerPage::tr("PLAYER","JUGADOR"),"JUGADOR")){
                N4_TestFailure("English to Latin American Spanish without a Castilian pack");return;
            }
            check=46;
        }else check=41;
        return;
    }
    if(check==46){
        BO1_CaptureMenu("language_419");check=44;return;
    }
    if(check==44){
        pressPlayer(K_LEFTARROW);
        if(LocalLanguage::current(LocalLanguage::Game)!=0){N4_TestFailure("Language restore");return;}
        BO1_Trace("Live interface selection PASS");
        if(std::getenv("NEXO_QA_ALL_LANGUAGES")){
            using namespace LocalLanguage;
            int voice=current(Voice),sub=current(Subtitle);
            for(int i=1;i<count;++i)if(installed(Game,i)){
                N4_TestFailure("Expected an English-only fixture");return;
            }
            unsigned seen=0;
            for(int step=0;step<14;++step){
                int lang=current(Game);
                if(!bundled(lang) || (seen&(1u<<lang)) || current(Voice)!=voice || current(Subtitle)!=sub ||
                   (lang!=0 && (!lookup("MENU_SETTINGS",false) || !strcmp(PlayerPage::tr("LANGUAGE","IDIOMA"),"LANGUAGE")))){
                    N4_TestFailure("Language loop or track change");return;
                }
                seen|=1u<<lang;
                pressPlayer(K_RIGHTARROW);
            }
            if(current(Game)!=0 || current(Voice)!=voice || current(Subtitle)!=sub){
                N4_TestFailure("Language wrap");return;
            }
            BO1_Trace("All 14 text choices and independent audio tracks PASS");
        }
        check=41;return;
    }
    if(check==41){
        if(PlayerPage::cursor!=1){N4_TestFailure("Language focus");return;}
        pressPlayer(K_DPAD_UP);
        for(int i=0;i<3;i++){
            auto k=PlayerPage::tracks[i];
            if(PlayerPage::hit(100,PlayerPage::trackTop(i)+9)!=i ||
               PlayerPage::hit(100,PlayerPage::trackTop(i)+25)!=-1){
                N4_TestFailure("Language mouse geometry");return;
            }
            const int current=LocalLanguage::current(k);
            BO1_Trace(va("Language QA row %d %s",i,PlayerPage::value(i)));
            if(!LocalLanguage::selectable(k,current) || PlayerPage::cursor!=i){N4_TestFailure("Installed language missing");return;}
#ifdef KISAK_SP
            if(k==LocalLanguage::Subtitle && getenv("NEXO_QA_MOVIE_TABLE")){
                using namespace LocalLanguage;
                const auto *movie=NexoMovie::source();
                if(!movie || movie->rowCount!=155){N4_TestFailure("Missing video subtitle table");return;}
                NexoMovie::Index index;
                index.build(movie);
                const bool canChange=selectable(Subtitle,latinAmerica);
                if(canChange && !choose(Subtitle,latinAmerica)){N4_TestFailure("Switch subtitle track");return;}
                int keyed=0,timed=0,resolved=0;
                for(int row=0;row<movie->rowCount;row++){
                    auto *a=&movie->values[row*4];
                    auto *id=index.key(a[3].string);
                    if(!id)continue;
                    ++keyed;
                    unsigned start=0,stop=0;
                    if(!NexoMovie::millis(a[1].string,start) || !NexoMovie::millis(a[2].string,stop) || stop<=start)continue;
                    ++timed;
                    const auto *raw=canChange?lookup(id,true):a[3].string;
                    const auto *line=NexoMovie::line(movie,index,a[0].string,start);
                    if(line && raw && !strcmp(raw,line))++resolved;
                }
                if(canChange && !choose(Subtitle,current)){N4_TestFailure("Restore subtitle track");return;}
                BO1_Trace(va("Cinematic refs=%u matched=%d times=%d resolved=%d es419=%d",index.count,keyed,timed,resolved,int(canChange)));
                if(resolved!=155){N4_TestFailure("Video subtitle resolution");return;}
            }
#endif
#ifdef KISAK_SP
            if(k==LocalLanguage::Subtitle && getenv("NEXO_QA_SUBTITLE_FIT")){
                using namespace LocalLanguage;
                // Read only cue IDs. Exercise the real pack loader, speaker labels,
                // font selection and channel 4 wrap boundaries in both aspect modes.
                FILE *keys=fopen("nexo-qa-subtitles.keys","rb");
                if(!keys)N4_TestFailure("Subtitle key fixture missing");
                for(int id=1;id<LocalLanguage::count;++id){
                    if(installed(Subtitle,id) || !selectable(Subtitle,id))continue;
                    if(!choose(Subtitle,id))N4_TestFailure("Unable to select subtitle track");
                    LocalLanguage::FontScope useSubtitle(true);
                    auto *font=UI_GetFontHandle(&scrPlaceView[0],0,.25f);
                    if(!font)N4_TestFailure("Subtitle font");
                    const float scale=R_NormalizedTextScale(font,.25f);
                    rewind(keys);
                    int checked=0,maxLines=0,maxBytes=0,overflow=0;
                    float widest=0.f;
                    char key[128];
                    while(fgets(key,sizeof key,keys)){
                        key[strcspn(key,"\r\n")]=0;
                        const char *cue=lookup(key,true);
                        if(!cue || !*cue)N4_TestFailure("Missing dialogue");
                        for(const char *s:{cue,bo1captions::withoutSpeaker(cue)}){
                            int lines=0,bytes=0;
                            while(*s){
                                const char *end=R_TextLineWrapPosition(s,512,520,font,scale);
                                if(!end || end<=s || end-s>=512 || ((*end&0xc0)==0x80))
                                    N4_TestFailure("Invalid subtitle wrap");
                                char row[512];
                                int n=int(end-s);
                                bytes+=n+1;
                                memcpy(row,s,n);
                                while(n>0 && (row[n-1]==' ' || row[n-1]=='\n'))--n;
                                row[n]=0;
                                const float width=R_TextWidth(row,0,font)*scale;
                                if(width>widest)widest=width;
                                ++lines;
                                if(width>520.01f || bytes>=2048 || lines>7){
                                    if(++overflow<8)BO1_Trace(va("Caption bounds key=%s width=%.1f rows=%d bytes=%d",key,width,lines,bytes));
                                }
                                s=end;
                                while(*s==' ')++s;
                            }
                            if(lines>maxLines)maxLines=lines;
                            if(bytes>maxBytes)maxBytes=bytes;
                        }
                        ++checked;
                    }
                    BO1_Trace(va("Subtitle fit %s cues=%d lines=%d maxwidth=%.1f bytes=%d overflow=%d",identifier(id),checked,maxLines,widest,maxBytes,overflow));
                    if(checked!=3611 || overflow)N4_TestFailure("Subtitle bounds");
                }
                fclose(keys);
                if(!choose(Subtitle,current))N4_TestFailure("Restore subtitle after fit check");
            }
#endif
            if(k==LocalLanguage::Subtitle && getenv("NEXO_QA_ALL_SUBTITLES")){
                using namespace LocalLanguage;
                const int ui=LocalLanguage::current(Game),voice=LocalLanguage::current(Voice);
                unsigned seen=0;
                for(int step=0;step<14;++step){
                    const int lang=LocalLanguage::current(k);
                    if(unsigned(lang)>=count || lang==6 || (seen&(1u<<lang)) ||
                       ui!=LocalLanguage::current(Game) || voice!=LocalLanguage::current(Voice) ||
                       (lang && (!lookup("CUBA_VOX_CUB1_S01_001A_CARL_M",true) ||
                                 !lookup("VIDSUBTITLES_CREEK_A_VIDEO11",false))) ||
                       (lang>=14 && (installed(Voice,lang) || installed(Subtitle,lang)))){
                        N4_TestFailure("Subtitle selection, independent track or cue failed");return;
                    }
                    seen|=1u<<lang;
                    pressPlayer(K_RIGHTARROW);
                }
                if(selectable(Subtitle,6) || LocalLanguage::current(k)!=current){
                    N4_TestFailure("Subtitle range or Castilian present in English fixture");return;
                }
                BO1_Trace("14 independent subtitle choices, SP and video cues PASS");
            }
            if(PlayerPage::nextLanguage(i,1)==current){
                pressPlayer(K_RIGHTARROW);
                if(LocalLanguage::current(k)!=current){N4_TestFailure("Language one option");return;}
            }
            pressPlayer(K_DPAD_DOWN);
        }
        pressPlayer(K_BUTTON_B);
        if(PlayerPage::active()){N4_TestFailure("Language back");return;}
        BO1_Trace("Language page PASS");check=5;return;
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
