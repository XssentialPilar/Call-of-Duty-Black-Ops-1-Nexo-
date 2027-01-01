if(step==1){
    if(!Named(name,NexoLan::zombies?"main_online":"main_text"))return;
    if(!action(NexoLan::zombies?"online_button1":nullptr,NexoLan::zombies?nullptr:"open live_flyout"))N4_TestFailure("no Online");
    if(Online::active())N4_TestFailure("Play intercepted");
    step=380;return;
}
// Isolated UI walk, before any invitation, clipboard, browser or transport
// action. Allow one presentation between capture and activating the next row.
if(step>=411 && step<=434 && std::getenv("NEXO_QA_FLYOUT")){
    const bool training=Named(std::getenv("NEXO_QA_FLYOUT"),"training");
    const bool lobby=Named(name,training?"menu_xboxlive_basictraining":"menu_xboxlive_privatelobby");
    if(Named(name,"basictraining_msg") || Named(name,"basictraining_difficulty")){
        BO1_CaptureMenu(Named(name,"basictraining_msg")?"training_intro":"training_level");
        if(!action(nullptr,"close self"))N4_TestFailure("training intro");
        return;
    }
    if(step==411 || step==413 || step==415 || step==417){
        if(!lobby)N4_TestFailure("Play expected lobby");
        if(step==411)BO1_CaptureMenu(training?"play_training":"play_offline");
        if(step==413 && !action(nullptr,"open select_map"))N4_TestFailure("Play maps");
        if(step==415 && !action(nullptr,"open select_game_mode"))N4_TestFailure("Play modes");
        if(step==417 && !action(nullptr,training?"open basictraining_settings":"open custom_game_create"))
            N4_TestFailure("Play options");
    }else if(step==414 || step==416){
        if(!Named(name,step==414?"select_map":"select_game_mode"))N4_TestFailure("Play chooser");
        if(training && step==416){
            const auto *previous=Dvar_GetString("ui_preview");
            const bool wasTeam=!Named(previous,"dm");
            BO1_Trace(va("Training mode before %s",previous));
            press(wasTeam?K_DOWNARROW:K_UPARROW);
            step=422;return;
        }
        BO1_CaptureMenu(step==414?(training?"training_maps":"offline_maps"):
                                  (training?"training_modes":"offline_modes"));
        step=step==414?420:421;return;
    }else if(step==422){
        const char *mode=Dvar_GetString("ui_preview");
        BO1_Trace(va("Training mode after %s",mode));
        if(!Named(mode,"dm"))N4_TestFailure("training selection did not switch to FFA");
        BO1_CaptureMenu("training_modes");
        step=421;return;
    }else if(step==420 || step==421){
        press(K_ESCAPE);step=step==420?415:417;return;
    }else if(step==418){
        if(!Named(name,training?"basictraining_settings":"custom_game_create"))N4_TestFailure("Play settings");
        BO1_CaptureMenu(training?"training_settings":"offline_settings");
    }else if(step==419 && !training){
        if(!action(nullptr,"custom_settings_general"))N4_TestFailure("general options");
        step=423;return;
    }else if(step==423){
        if(!Named(name,"custom_settings_general"))N4_TestFailure("general options page");
        BO1_CaptureMenu("offline_general");
        step=424;return;
    }else if(step>=424 && step<=432){
        static const char *const pages[]={
            "popup_respawn_settings","popup_lives_and_health_settings","popup_team_settings"};
        const char *page=pages[(step-424)/3];
        switch((step-424)%3){
        case 0:
            if(!Named(name,"custom_settings_general") || !action(nullptr,page))
                N4_TestFailure("general settings submenu");
            break;
        case 1:
            if(!Named(name,page))N4_TestFailure("wrong general settings submenu");
            BO1_CaptureMenu(page);break;
        case 2:press(K_ESCAPE);break;
        }
    }else if(step==419 || step==433){
        BO1_Trace(training?"Training menu walk PASS":"Offline menu walk PASS");
        Cbuf_AddText(0,"quit\n");step=96;return;
    }
    ++step;
    return;
}
if(step>=380 && step<=410 && std::getenv("NEXO_QA_FLYOUT")){
    if(!Named(name,NexoLan::zombies?"menu_xboxlive":"live_flyout"))return;
    auto focusRow=[&](bool join){
        const char *id=NexoLan::zombies?(join?"directory_zombie_join":"directory_zombie_host"):
            (join?"ThirdFlyout":"SecondFlyout");
        for(int i=0;i<menu->itemCount;i++){
            auto *it=menu->items[i];
            if(it && Named(it->window.name,id) &&
               (Window_HasFocus(0,&it->window) || Item_SetFocus(0,dc,it,dc->cursor.x,dc->cursor.y))){
                Menu_SetCursorItem(dc->contextIndex,menu,i);
                return;
            }
        }
        N4_TestFailure("missing private option");
    };
    switch(step++){
    case 380:
        BO1_CaptureMenu("play_menu");
        if(std::getenv("NEXO_QA_LOBBY_ONLY"))step=410;
        break;
    case 381:
        if(!action(NexoLan::zombies?"directory_zombie_browser":"FirstFlyout",nullptr))N4_TestFailure("directory");
        break;
    case 382:if(!Online::entry)N4_TestFailure("directory entry");BO1_CaptureMenu("play_profile");break;
    case 383:press(K_DOWNARROW);break;
    case 384:BO1_CaptureMenu("play_guest");break;
    case 385:press(K_DOWNARROW);break;
    case 386:BO1_CaptureMenu("play_launcher");break;
    case 387:press(K_ESCAPE);break;
    case 388:case 399:focusRow(step==400);break;
    case 389:case 400:BO1_CaptureMenu(step==401?"play_join":"play_host");break;
    case 390:case 401:press(K_ENTER);break;
    case 391:case 402:
        if(!Online::Pair::open || Online::Pair::hosting!=(step==392))N4_TestFailure("pair page");
        BO1_CaptureMenu(step==392?"play_new":"play_link");break;
    case 392:case 403:
        if(Online::Pair::rows()!=2)N4_TestFailure("expected automatic route");
        press(K_DOWNARROW);press(K_ENTER);break;
    case 393:case 404:
        if(!Online::Pair::expanded)N4_TestFailure("pair options");
        BO1_CaptureMenu(step==394?"play_new_more":"play_link_more");break;
    case 394:case 405:press(K_DOWNARROW);break;
    case 395:case 406:BO1_CaptureMenu(step==396?"play_new_route":"play_link_route");break;
    case 396:case 407:press(K_ESCAPE);break;
    case 397:case 408:if(Online::active())press(K_ESCAPE);break;
    case 398:case 409:
        if(Online::active() || NexoOnline::pending())N4_TestFailure("back to Play");
        break;
    case 410:
        BO1_Trace("Play menu walk PASS");
        if(!NexoLan::zombies && (Named(std::getenv("NEXO_QA_FLYOUT"),"training") ||
                                 Named(std::getenv("NEXO_QA_FLYOUT"),"offline"))){
            if(!action(Named(std::getenv("NEXO_QA_FLYOUT"),"training")?"FourthFlyout":"FifthFlyout",nullptr))
                N4_TestFailure("training/offline action");
            step=411;break;
        }
        Cbuf_AddText(0,"quit\n");step=96;break;
    }
    return;
}
if(step==380 || step==381 || step==382 || step==383){
    if(!Named(name,NexoLan::zombies?"menu_xboxlive":"live_flyout"))return;
    const bool testPrivate=std::getenv("NEXO_QA_HOST_ONLY")!=nullptr;
    const bool link=joining && std::getenv("NEXO_QA_ICE");
    const char *id=NexoLan::zombies?(link?"directory_zombie_join":"directory_zombie_host"):
        (link?"ThirdFlyout":"SecondFlyout");
    if(step==380){
        if(Online::active() || NexoOnline::pending())N4_TestFailure("native flyout");
        BO1_CaptureMenu("play_menu");
        if(!action(NexoLan::zombies?"directory_zombie_browser":"FirstFlyout",nullptr))N4_TestFailure("missing browser");
        step=381;return;
    }
    if(step==381){
        if(!Online::entry || NexoOnline::pending())N4_TestFailure("missing account card");
        BO1_CaptureMenu("online_access");
        if(!testPrivate){step=301;return;}
        press(K_ESCAPE);
        if(Online::active())N4_TestFailure("browser back");
        for(int i=0;i<menu->itemCount;++i){
            auto *it=menu->items[i];
            if(Named(it->window.name,id) && (Window_HasFocus(0,&it->window) || Item_SetFocus(0,dc,it,dc->cursor.x,dc->cursor.y))){
                Menu_SetCursorItem(dc->contextIndex,menu,i);
                step=382;return;
            }
        }
        N4_TestFailure("private row focus");return;
    }
    if(step==382)BO1_CaptureMenu(link?"play_join":"play_host");
    press(K_ENTER);
    if(Online::tab!=1 || !Online::Pair::open || Online::Pair::hosting==link || NexoOnline::pending())
        N4_TestFailure("private route");
    if(step==382){
        press(K_ESCAPE);
        if(Online::active() || Menu_GetFocused(dc)!=menu)N4_TestFailure("flyout back");
        step=383;return;
    }
    BO1_Trace("Native flyout and return PASS");
    step=318;return;
}
// Two local test processes only. The synthetic invitation is exchanged
// through a short-lived local mapping, never the user's clipboard or files.
if(step==318 && std::getenv("NEXO_QA_ICE")){
    if(!Online::Pair::open || Online::Pair::hosting==joining || Online::Pair::stun!=(std::getenv("NEXO_QA_INTERNET")!=nullptr))N4_TestFailure("P2P panel");
    BO1_CaptureMenu("ice_pair");step=319;return;
}
if(step==319){
    press(K_DOWNARROW);press(K_ENTER);
    if(!Online::Pair::expanded || Online::Pair::rows()!=(joining && !Online::Pair::personal?4:3))N4_TestFailure("advanced options");
    press(K_DOWNARROW);
    if(Online::row!=2)N4_TestFailure("connection selector focus");
    const bool privacy=NexoLan::Ice::bridgeOnly();
    press(K_RIGHTARROW);
    if(privacy==NexoLan::Ice::bridgeOnly())N4_TestFailure("connection selector next");
    press(K_LEFTARROW);
    if(privacy!=NexoLan::Ice::bridgeOnly())N4_TestFailure("connection selector back");
    step=385;return;
}
if(step==385){
    BO1_CaptureMenu("connection_arrows");step=386;return;
}
if(step==386){
    press(K_UPARROW);press(K_ENTER);press(K_UPARROW);
    if(Online::Pair::expanded || Online::row)N4_TestFailure("collapse options");
    step=320;return;
}
if(step==328){
    // MP closes the stock private lobby first and processes frontend
    // cleanup on the next frame. Check the resulting state, not the keypress.
    if(NexoLan::Ice::sharedHost() || NexoLan::Lobby::host())N4_TestFailure("room not closed");
    BO1_Trace("Host closed room PASS");step=104;return;
}
if(step>=320 && step<=327){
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
    static bool retried=false;
    static unsigned pastedAt=0;
    if(std::getenv("NEXO_QA_SHARED") && (step==320 || step>=326)){
        if(std::getenv("NEXO_QA_REVERSE")){
            const bool both=std::getenv("NEXO_QA_BOTH")!=nullptr;
            if(joining && step==320){
                if(both){
                    if(InterlockedCompareExchange(&exchange->answerReady,1,1)!=1)return;
                    Online::Pair::pasteShared(exchange->answer);
                    if(!ice::sharedGuest() || Online::Pair::rows()!=1)N4_TestFailure("single join option");
                    if(!ice::reversePending(Online::Pair::addressMode()))N4_TestFailure("simultaneous fixture");
                }else if(!ice::createGuestLink(Online::Pair::addressMode()))N4_TestFailure("guest link fixture");
                if(!ice::waitingForHost() || ice::sharedHost())N4_TestFailure("guest listener");
                step=326;return;
            }
            if(joining && step==326){
                const auto *link=ice::roomCode();
                if(!link)return;
                I_strncpyz(exchange->offer,link,sizeof exchange->offer);
                InterlockedExchange(&exchange->offerReady,1);
                BO1_Trace("Guest invitation sent to host");step=323;return;
            }
            if(!joining && step==326){
                if(both && !InterlockedCompareExchange(&exchange->answerReady,0,0)){
                    const auto *link=ice::roomCode();
                    if(!link)return;
                    I_strncpyz(exchange->answer,link,sizeof exchange->answer);
                    // Make the original route unusable. Keep the room's socket.
                    if(!ice::renewRoom())N4_TestFailure("withhold direct response");
                    InterlockedExchange(&exchange->answerReady,1);
                    BO1_Trace("Testing simultaneous ICE checks");
                }
                if(InterlockedCompareExchange(&exchange->offerReady,1,1)!=1)return;
                if(waitingPlayers())N4_TestFailure("premature guest");
                press(K_F1);
                if(Party::page!=Party::Page::Link)N4_TestFailure("missing room link panel");
                // A paste shortcut must never open a reverse route from F1.
                CL_CharEvent(0,22);
                if(Party::focus!=0 || ice::guestContact()==ice::Contact::Checking)
                    N4_TestFailure("unexpected reverse shortcut");
                press(K_ESCAPE);
                if(!ice::contactGuest(exchange->offer,NexoLan::seats-room.count))N4_TestFailure("reverse fixture");
                if(waitingPlayers())N4_TestFailure("unauthenticated guest listed");
                BO1_Trace("Host initiated outbound contact");step=327;return;
            }
        }
        if(step==327){
            if(std::getenv("NEXO_QA_OFFLINE") && !retried){
                if(!InterlockedCompareExchange(&exchange->answerReady,1,1))return;
                if(waitingPlayers())N4_TestFailure("revoked admission");
                BO1_Trace("Revoked admission blocked PASS");
                if(!std::getenv("NEXO_QA_RETRY")){step=104;return;}
                retried=true;
                I_strncpyz(exchange->offer,ice::roomCode(),sizeof exchange->offer);
                InterlockedExchange(&exchange->offerReady,2);return;
            }
            const int required=std::getenv("NEXO_QA_TWO_GUESTS")?2:1;
            if(waitingPlayers()<required)return;
            if(std::getenv("NEXO_QA_KICK")){
                using Party::Admission::View;
                press(K_F1);press(K_UPARROW);press(K_ENTER);press(K_ENTER);
                if(Party::Admission::view!=View::Confirm || Party::focus!=0)N4_TestFailure("guest confirmation");
                press(K_ENTER);
                if(Party::Admission::view!=View::Guests || waitingPlayers()<required)N4_TestFailure("cancel removal");
                press(K_ENTER);press(K_DOWNARROW);press(K_ENTER);
                if(!ice::roomLocked() || ice::roomCode() || waitingPlayers()!=required-1)
                    N4_TestFailure("remove guest without closing other channels");
                press(K_ESCAPE);
                SecureZeroMemory(exchange->offer,sizeof exchange->offer);
                UnmapViewOfFile(exchange);CloseHandle(handle);handle=nullptr;exchange=nullptr;
                BO1_Trace("Guest removal and admission lock PASS");
                step=104;return;
            }
#ifndef KISAK_SP
            if(std::getenv("NEXO_QA_RANKS")){
                static const DWORD joinedAt=GetTickCount();
                for(int i=0;i<required;++i){
                    const int row=room.count+i;
                    int rank=-1,prestige=-1;
                    NexoLan::Cards::Wire card{};
                    if(!NexoLan::Cards::rosterRank(-1,row,rank,prestige) || !NexoLan::Cards::lookup(row,card)){
                        if(GetTickCount()-joinedAt>8000)N4_TestFailure("missing guest rank or card");
                        return;
                    }
                    BO1_Trace(va("Guest roster PASS row=%d rank=%d prestige=%d elapsed=%u ms",
                                 row,rank,prestige,unsigned(GetTickCount()-joinedAt)));
                }
            }
#endif
            if(std::getenv("NEXO_QA_CLOSE") || std::getenv("NEXO_QA_SILENT")){
                if(std::getenv("NEXO_QA_SILENT")){
                    BO1_Trace("Simulating silent host loss");step=104;return;
                }
                static unsigned seen=GetTickCount();
                if(GetTickCount()-seen<3000)return;
                press(K_ESCAPE);step=328;return;
            }
            if(!ice::renewRoom() || !ice::unlimited())N4_TestFailure("rotate link while connected");
            if(std::getenv("NEXO_QA_SHARED_CLOSED"))room.joinInProgress=false;
            BO1_CaptureMenu("shared_host_ready");
            BO1_Trace(va("Shared lobby ready visitors=%d",waitingPlayers()));
            BO1_Trace(va("Bridge guests=%u",ice::relayCount()));
            SecureZeroMemory(exchange->offer,sizeof exchange->offer);
            UnmapViewOfFile(exchange);CloseHandle(handle);handle=nullptr;exchange=nullptr;
            step=7;return;
        }
        if(step==326){
            if(waitingPlayers() || commit())N4_TestFailure("started without guest");
            if(!ice::roomCode())N4_TestFailure("missing room code");
            if(std::getenv("NEXO_QA_LOCK")){
                char old[ice::maxCode]{};
                I_strncpyz(old,ice::roomCode(),sizeof old);
                press(K_F1);press(K_UPARROW);press(K_UPARROW);press(K_ENTER);
                if(!ice::roomLocked() || ice::roomCode() || ice::admissionCapacity() || !Party::hiddenLink)
                    N4_TestFailure("lock admission");
                press(K_DOWNARROW);press(K_ENTER);
                if(ice::roomLocked() || !ice::roomCode() || !strcmp(old,ice::roomCode()) || !Party::hiddenLink)
                    N4_TestFailure("reopen with new invitation");
                SecureZeroMemory(old,sizeof old);
                press(K_DOWNARROW);press(K_ENTER);press(K_ESCAPE);
                if(!ice::unlimited())N4_TestFailure("restore shared test timer");
                BO1_Trace("Room lock and link replacement PASS");
            }
            if(ice::inboundContact()!=ice::Contact::Idle)N4_TestFailure("unexpected inbound request");
            BO1_Trace(va("Online room lease=%d public_candidate=%d",int(ice::roomPort()==ice::PortState::Temporary),int(ice::publicRoute())));
            I_strncpyz(exchange->offer,ice::roomCode(),sizeof exchange->offer);
            if(std::getenv("NEXO_QA_OFFLINE") && !ice::renewRoom())N4_TestFailure("revoke link");
            InterlockedExchange(&exchange->offerReady,1);
            BO1_Trace("Shared lobby waiting for guests");step=327;return;
        }
        if(!joining){
            press(K_ENTER);
            if(!ice::sharedHost() || Party::page!=Party::Page::Name)N4_TestFailure("create shared lobby");
            step=26;return;
        }
        const LONG generation=retried?2:1;
        if(InterlockedCompareExchange(&exchange->offerReady,generation,generation)!=generation)return;
        pastedAt=GetTickCount();
        Online::Pair::pasteShared(exchange->offer);
        if(!ice::sharedGuest() || Online::Pair::notice!=Online::Notice::None)N4_TestFailure("shared link");
        if(Online::Pair::rows()!=1 || ice::waitingForHost())
            N4_TestFailure("ordinary paste must not request a reply");
        BO1_Trace("Single room link PASS");
        Online::Pair::copied=true;
        step=323;return;
    }
    if(step==320){
        if(joining){
            if(ice::phase()==ice::Phase::Idle){press(K_ENTER);return;}
            if(ice::phase()==ice::Phase::Gathering)return;
            const auto *pass=ice::visibleCode();
            if(!pass || !ice::exportCode(exchange->answer) || std::strcmp(pass,exchange->answer))N4_TestFailure("guest pass");
            press(K_F2);
            if(!Online::Pair::concealed)N4_TestFailure("hide pass");
            press(K_F2);
            if(Online::Pair::concealed)N4_TestFailure("show pass");
            Online::Pair::passSent=true;
            InterlockedExchange(&exchange->answerReady,1);
        }else{
            if(!InterlockedCompareExchange(&exchange->answerReady,0,1))return;
            if(!ice::importCode(true,false,exchange->answer))N4_TestFailure("host pass");
            SecureZeroMemory(exchange->answer,sizeof exchange->answer);
        }
        step=321;return;
    }
    if(step==321){
        if(joining){
            if(!InterlockedCompareExchange(&exchange->offerReady,1,1))return;
            if(!ice::importCode(false,false,exchange->offer))N4_TestFailure("ICE offer");
            SecureZeroMemory(exchange->offer,sizeof exchange->offer);
        }else{
            if(ice::phase()==ice::Phase::Gathering)return;
            char reference[ice::maxCode]{};
            if(!ice::exportCode(reference) || !ice::exportCode(exchange->offer) ||
               std::strcmp(reference,exchange->offer) || !ice::seconds())N4_TestFailure("host link");
            SecureZeroMemory(reference,sizeof reference);
            Online::Pair::copied=true;
            InterlockedExchange(&exchange->offerReady,1);
        }
        step=322;return;
    }
    if(step==322){
        if(!joining){
            if(!ice::seconds())N4_TestFailure("host timer");
            if(!InterlockedCompareExchange(&exchange->answerReady,0,1))return;
            if(!ice::importCode(true,false,exchange->answer))N4_TestFailure("ICE answer");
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
        if(std::getenv("NEXO_QA_OFFLINE") && !retried){
            static bool captured=false,second=false;
            const unsigned now=GetTickCount(),elapsed=now-pastedAt;
            constexpr unsigned deadline=ice::roomCheckMs+ice::roomRetryWindowMs;
            if(!captured){BO1_CaptureMenu("room_checking");captured=true;}
            if(Party::joiningRoom.retrying && !second){
                const auto first=Party::joiningRoom.started-pastedAt;
                if(first<ice::roomCheckMs || first>ice::roomCheckMs+1000u)N4_TestFailure("first attempt timer");
                BO1_Trace(va("Automatic retry PASS first_ms=%u",first));
                second=true;BO1_CaptureMenu("room_retry");return;
            }
            if(second && std::getenv("NEXO_QA_CANCEL")){
                press(K_ESCAPE);
                if(ice::phase()!=ice::Phase::Idle || ice::active() || ice::sharedGuest() || NexoLan::secureActive())
                    N4_TestFailure("retry not cancelled");
                BO1_Trace("Cancel automatic retry PASS");
                InterlockedExchange(&exchange->answerReady,1);step=104;return;
            }
            if(elapsed>deadline+3000u || ice::active() || !Online::Pair::open)
                N4_TestFailure("stale link escaped timeout");
            if(Online::Pair::notice!=Online::Notice::NoReply)return;
            if(ice::phase()!=ice::Phase::Idle || NexoLan::secureActive())N4_TestFailure("stale route");
            BO1_CaptureMenu("room_unavailable");
            if(!second || elapsed<deadline || elapsed>deadline+2000u)N4_TestFailure("room timer");
            BO1_Trace(va("Unavailable room PASS elapsed_ms=%u",elapsed));
            InterlockedExchange(&exchange->answerReady,1);
            retried=std::getenv("NEXO_QA_RETRY")!=nullptr;
            step=retried?320:104;return;
        }
        if(ice::phase()==ice::Phase::Failed)N4_TestFailure("ICE timeout");
        if(!ice::active())return;
        BO1_CaptureMenu("ice_connected");
        if(Online::row!=0 || ice::count()!=1)N4_TestFailure("ICE result");
        UnmapViewOfFile(exchange);CloseHandle(handle);handle=nullptr;exchange=nullptr;
        BO1_Trace(ice::relayCount()?"Bridge paired":Online::Pair::stun?"ICE paired in automatic mode":"ICE paired without STUN");
        step=324;return;
    }
    if(ice::sharedGuest() && !Online::Pair::askName){
        if(!ice::active() || !Party::showing() || (Party::page!=Party::Page::Inspect &&
            Party::page!=Party::Page::Ready && Party::page!=Party::Page::GuestKey))N4_TestFailure("automatic shared join");
        step=72;return;
    }
    if(!ice::sharedGuest())press(K_ENTER);
    if(!Party::showing() || Party::page!=Party::Page::Name || !ice::active())N4_TestFailure("P2P name");
    step=26;return;
}
if(step==318){press(K_ENTER);step=384;return;}
if(step==384){
    BO1_Trace(va("host result menu=%s page=%d",name,int(Party::page)));
    if(Online::active() || NexoOnline::pending())N4_TestFailure("host did not open");
    if(Party::page!=Party::Page::Name || !Party::showing())N4_TestFailure("secure host");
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
    if(Online::Access::index!=1)N4_TestFailure("guest option");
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
    if(Online::tab!=0)N4_TestFailure("T5 browser entry");
    ++step;return;
}
if(step>=3 && step<3+Online::tabCount){
    if(!bo1pad::Online::active()){N4_TestFailure("online closed");return;}
    if(step==3 && NexoOnline::pending())return;
    if(step==3 && !bo1pad::Online::data.valid)N4_TestFailure("directory HTTPS");
    const char* shots[]={"online_browser","online_friends","online_recent"};
    static bool shot=false;
    if(!shot){if(bo1pad::Online::tab!=Online::directoryTabs[step-3])N4_TestFailure("T5 tab");BO1_CaptureMenu(shots[step-3]);shot=true;return;}
    shot=false;if(++step<3+Online::tabCount)press(K_RIGHTARROW);else step=8;return;
}
if(step==8){
    press(K_ESCAPE);
    if(bo1pad::Online::active())N4_TestFailure("T5 close");
    BO1_Trace("T5 menu PASS");
    step=104;
}
