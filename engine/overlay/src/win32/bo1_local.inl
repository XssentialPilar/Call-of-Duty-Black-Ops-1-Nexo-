// Compiled in win_main.cpp. Each engine keeps its own Direct3D device, window,
// frontend and UI stack. Only the foreground owner may initiate a handoff.
#include <cstdio>
#include <cwchar>
#include <cstdlib>
#ifdef BO1_LOCAL_MODULES
#include <ui/bo1_buttons.h>
#include <ui/bo1_profile_name.h>
#include "bo1_languages.h"
#include "bo1_store.inl"
#include <client_mp/cl_main_mp.h>
#include <qcommon/common.h>
#include <live/live_storage.h>

// No text formatting, allocation or file access in the menu callback.
namespace MenuNotices {
    HANDLE eventHandle=nullptr, worker=nullptr;
    volatile LONG count[2]{}, stopping=0;
    DWORD WINAPI process(void*) {
        SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
        const auto dir=std::string(BO1_Home())+"\\Registros";
        const auto path=dir+
#ifdef KISAK_SP
            "\\menu-sp.log";
#else
            "\\menu-mp.log";
#endif
        while (WaitForSingleObject(eventHandle,INFINITE)==WAIT_OBJECT_0) {
            bool done=InterlockedCompareExchange(&stopping,0,0)!=0;
            LONG n[]={InterlockedExchange(count,0),InterlockedExchange(count+1,0)};
            if ((n[0] || n[1]) && BO1Store::makeDir(dir)) {
                WIN32_FILE_ATTRIBUTE_DATA info{};
                if (GetFileAttributesExA(path.c_str(),GetFileExInfoStandard,&info) &&
                    (info.nFileSizeHigh || info.nFileSizeLow>=256*1024))
                    MoveFileExA(path.c_str(),(path+".bak").c_str(),MOVEFILE_REPLACE_EXISTING);
                if (auto fp=std::fopen(path.c_str(),"ab")) {
                    SYSTEMTIME time{};
                    GetLocalTime(&time);
                    for (int i=0;i<2;++i) for (LONG j=0;j<n[i];++j)
                        std::fprintf(fp,"%04u-%02u-%02u %02u:%02u:%02u %s\n",
                            time.wYear,time.wMonth,time.wDay,time.wHour,time.wMinute,time.wSecond,
                            i ? "xstopprivateparty" : "xstopparty");
                    std::fclose(fp);
                }
            }
            if (done) break;
        }
        return 0;
    }
    void start() {
        eventHandle=CreateEventW(nullptr,FALSE,FALSE,nullptr);
        if (eventHandle) worker=CreateThread(nullptr,0,process,nullptr,0,nullptr);
        if (!worker) BO1_Trace("menu log unavailable");
    }
    void stop() {
        if (!worker) return;
        InterlockedExchange(&stopping,1);
        SetEvent(eventHandle);
        if (WaitForSingleObject(worker,500)==WAIT_OBJECT_0) CloseHandle(eventHandle);
        CloseHandle(worker);
    }
}
void BO1_MenuNotice(bool privateParty) {
    using namespace MenuNotices;
    if (worker && !InterlockedCompareExchange(&stopping,0,0) &&
        InterlockedIncrement(count+(privateParty ? 1 : 0))==1) SetEvent(eventHandle);
}
#endif

#ifdef BO1_LOCAL_MODULES
void BO1_ImageStats();
#endif
namespace LocalModes {
#ifdef KISAK_SP
    constexpr LONG me = 0;
#else
    constexpr LONG me = 1;
#endif
    constexpr LONG other = 1 - me;
    struct Shared {
        DWORD cookie, pid[2];
        volatile LONG owner, wanted, ready[2], closing, windowed;
        volatile LONG saved[2];
        volatile LONG bootPulse, bootGuard, simulatedHang, retiring;
        DWORD requestedAt;
        volatile LONG inputDevice;
#ifdef BO1_LOCAL_MODULES
        bo1pad::TemporaryNames temporaryNames;
#endif
    };
    constexpr DWORD cookie = 0x35424f4c;
    Shared *page = nullptr;
    HANDLE mapping = nullptr, parent = nullptr, child = nullptr, wake[2]{};
    HANDLE instance = nullptr;
    wchar_t directory[MAX_PATH]{};
    volatile LONG mutedWindow = me == 1;
    bool pending, fail, quitting, cleanMenu, lostMP;
    // Release only devices which actually own the monitor.
    enum : LONG { Full=0, Window=1, Parked=2 };
    volatile LONG physicalExclusive=0;
    volatile LONG refreshDirty=1;
    volatile LONG layoutPending=0;
    volatile LONG applied=Parked, requested=Parked;
    DWORD pendingSince, showError;
    bool retried=false;
    bool preloadChecked=false, waitingForFocus=false;
    DWORD focusLostAt=0;
    LONG read(volatile LONG &v) { return InterlockedCompareExchange(&v,0,0); }
    void closeHandle(HANDLE &h) {
        if (h && h != INVALID_HANDLE_VALUE) CloseHandle(h);
        h = nullptr;
    }
    void error(const char *why) {
        lostMP = std::strcmp(why,"MP closed unexpectedly")==0;
#ifdef BO1_LOCAL_MODULES
        BO1_Emergency(why);
#else
        BO1_Trace(why);
#endif
        pending = false;
        fail = true;
        showError = GetTickCount();
    }
    bool spawn() {
        if (me != 0 || child || !page || read(page->closing)) return false;
        InterlockedExchange(&page->retiring,0);
        wchar_t file[MAX_PATH]{}, cmd[1024]{};
#ifdef BO1_LOCAL_MODULES
        if (GetModuleFileNameW(nullptr,file,MAX_PATH) >= MAX_PATH ||
#else
        if (swprintf_s(file,L"%s\\BO1Local-MP.exe",directory) < 0 ||
#endif
            GetFileAttributesW(file)==INVALID_FILE_ATTRIBUTES) return false;
        // Pass only an unnamed mapping, two wake events and a wait-only handle.
        // No global window messages, directory service or TCP control port.
        HANDLE handles[]={mapping,parent,wake[0],wake[1]};
        SIZE_T bytes=0;
        InitializeProcThreadAttributeList(nullptr,1,0,&bytes);
        if (!bytes) return false;
        auto *attrs = static_cast<PPROC_THREAD_ATTRIBUTE_LIST>(HeapAlloc(GetProcessHeap(),0,bytes));
        if (!attrs) return false;
        bool ok=false;
        if (InitializeProcThreadAttributeList(attrs,1,0,&bytes)) {
            if (UpdateProcThreadAttribute(attrs,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                    handles,sizeof(handles),nullptr,nullptr)) {
                STARTUPINFOEXW si{};
                si.StartupInfo.cb=sizeof(si);
                si.lpAttributeList=attrs;
                if (N4_BackgroundTest()) {
                    si.StartupInfo.dwFlags=STARTF_USESHOWWINDOW;
                    si.StartupInfo.wShowWindow=SW_HIDE;
                }
                PROCESS_INFORMATION pi{};
                swprintf_s(cmd,L"\"%s\" --local-peer %u %u %u %u",file,
                    HandleToUlong(mapping),HandleToUlong(parent),HandleToUlong(wake[0]),HandleToUlong(wake[1]));
                InterlockedExchange(&page->ready[1],0);
                InterlockedExchange(&page->saved[1],0);
                InterlockedExchange(&page->bootGuard,0);
                InterlockedExchange(&page->bootPulse,LONG(GetTickCount()));
                if (CreateProcessW(file,cmd,nullptr,nullptr,TRUE,EXTENDED_STARTUPINFO_PRESENT,
                                   nullptr,directory,&si.StartupInfo,&pi)) {
                    child=pi.hProcess;
                    page->pid[1]=pi.dwProcessId;
                    CloseHandle(pi.hThread);
                    ok=true;
                }
            }
            DeleteProcThreadAttributeList(attrs);
        }
        HeapFree(GetProcessHeap(),0,attrs);
        return ok;
    }
    bool init(char *cmd) {
        wchar_t full[MAX_PATH]{};
        if (GetModuleFileNameW(nullptr,full,MAX_PATH)>=MAX_PATH) return false;
        wchar_t *tail=std::wcsrchr(full,L'\\');
        if (!tail) return false;
#ifndef BO1_LOCAL_MODULES
        if (_wcsicmp(tail+1,me ? L"BO1Local-MP.exe" : L"BO1Local.exe")) return true;
#endif
        *tail=0;
        wcscpy_s(directory,full);
        if (!SetCurrentDirectoryW(directory)) return false;
#ifdef BO1_LOCAL_MODULES
        if (!BO1Store::init()) return false;
#endif
        if (!me) {
#ifdef BO1_LOCAL_MODULES
            const auto lock=std::string(BO1_Home())+"\\sesion.local";
            instance=CreateFileA(lock.c_str(),GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,
#else
            instance=CreateFileW(L"sesion.local",GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,
#endif
                                FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,nullptr);
            if (instance==INVALID_HANDLE_VALUE) return false;
            SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
            mapping=CreateFileMappingW(INVALID_HANDLE_VALUE,&sa,PAGE_READWRITE,0,sizeof(Shared),nullptr);
            wake[0]=CreateEventW(&sa,FALSE,FALSE,nullptr);
            wake[1]=CreateEventW(&sa,FALSE,FALSE,nullptr);
            if (!mapping || !wake[0] || !wake[1] || !DuplicateHandle(GetCurrentProcess(),GetCurrentProcess(),
                  GetCurrentProcess(),&parent,SYNCHRONIZE,TRUE,0)) return false;
        } else {
            unsigned h[4]{};
            if (sscanf_s(cmd,"--local-peer %u %u %u %u",h,h+1,h+2,h+3)!=4) return false;
            mapping=ULongToHandle(h[0]); parent=ULongToHandle(h[1]);
            wake[0]=ULongToHandle(h[2]); wake[1]=ULongToHandle(h[3]);
            if (WaitForSingleObject(parent,0)!=WAIT_TIMEOUT) return false;
        }
        page=static_cast<Shared*>(MapViewOfFile(mapping,FILE_MAP_WRITE,0,0,sizeof(Shared)));
        if (!page) return false;
        if (!me) {
            page->cookie=cookie;
            page->pid[0]=GetCurrentProcessId();
        } else if (page->cookie!=cookie || read(page->closing)) return false;
        BO1_Trace("boot");
#ifdef BO1_LOCAL_MODULES
        if (!BO1Store::recover()) {
            BO1_Emergency("config damaged, originals preserved");
            if (!N4_BackgroundTest() && !me)
                MessageBoxW(nullptr,L"No se pudo recuperar el perfil. Se conservaron los archivos de BO1 Local.",
                            L"Call of Duty: Black Ops",MB_OK|MB_ICONERROR);
            return false;
        }
        if(me && !read(page->bootGuard))
            InterlockedExchange(&page->bootPulse,LONG(GetTickCount()));
        if(N4_BackgroundTest())MenuNotices::start();
#endif
        return true;
    }
    void preload() {
        if (!page || me || child) return;
        BO1_Trace("MP on demand");
    }
    // The only disposable peer is the hidden, never activated MP loader.
    // Ready or saving permanently protects it, even after a later handoff.
    bool cancelFrozenBoot(DWORD silence) {
        if (me || !child || read(page->owner)!=0 || read(page->wanted)!=0 ||
            read(page->ready[1]) || GetTickCount()-DWORD(read(page->bootPulse))<silence ||
            InterlockedCompareExchange(&page->bootGuard,2,0)!=0) return false;
        if (!TerminateProcess(child,ERROR_TIMEOUT)) {
            InterlockedExchange(&page->bootGuard,0);
            return false;
        }
        BO1_Trace("unresponsive MP preload stopped");
        return true;
    }
    void options(char *cmd, size_t size) {
        if (!page) return;
        const bool intro=!me && (!N4_BackgroundTest() || std::getenv("BO1_QA_INTRO"));
        const char *normal=intro ?
            "+set ui_autoContinue 0 +set ui_skipMainLockout 0 +set onlinegame 0 +set bo1_directory_publish 0 " :
            "+set com_introPlayed 1 +set ui_autoContinue 1 +set ui_skipMainLockout 1 "
            "+set onlinegame 0 +set bo1_directory_publish 0 ";
        const char *qa="+set logfile 1 +set r_mode 1280x720 +set r_aaSamples 1 +set com_maxfps 40 +set snd_menu_cinematic 0 ";
        if(N4_BackgroundTest() && std::getenv("NEXO_QA_43"))
            qa="+set logfile 1 +set r_mode 1024x768 +set r_aaSamples 1 +set com_maxfps 40 +set snd_menu_cinematic 0 ";
        if(N4_BackgroundTest() && std::getenv("NEXO_QA_1610"))
            qa="+set logfile 1 +set r_mode 1920x1200 +set r_aaSamples 1 +set com_maxfps 40 +set snd_menu_cinematic 0 ";
        if(N4_BackgroundTest() && std::getenv("NEXO_QA_FULLHD"))
            qa="+set logfile 1 +set r_mode 1920x1080 +set r_aaSamples 1 +set com_maxfps 40 +set snd_menu_cinematic 0 ";
        if(N4_BackgroundTest() && std::getenv("NEXO_QA_MSAA"))
            qa="+set logfile 1 +set r_mode 1280x720 +set r_aaSamples 4 +set r_smaa 0 +set com_maxfps 40 +set snd_menu_cinematic 0 ";
        const char *scenario=std::getenv("BO1_MENU_TRACE");
        if (N4_BackgroundTest() && scenario && (!std::strcmp(scenario,"profile") || std::getenv("BO1_QA_PROFILE")))
            qa="+set logfile 1 +set snd_menu_cinematic 0 ";
        sprintf_s(cmd,size,"%s%s",normal,N4_BackgroundTest()?qa:"");
    }
    void stop() {
        if (!page) return;
#ifdef BO1_LOCAL_MODULES
        if(N4_BackgroundTest()) {
            BO1_ImageStats();
        }
#endif
        BO1_Trace("shutdown");
        if (!me || read(page->owner)==me) InterlockedExchange(&page->closing,1);
        SetEvent(wake[other]);
#ifdef BO1_LOCAL_MODULES
        MenuNotices::stop();
#endif
        // Keep the shared section alive until process exit (render thread).
        // The process handle, not its PID or name, identifies our own peer.
        // Both engines already saved and started independent teardown.
        if (!me && child) {
            DWORD status=WaitForSingleObject(child,6000);
            if (status==WAIT_TIMEOUT) {
                BO1_Trace("waiting for peer shutdown");
                cancelFrozenBoot(6000);
                status=WaitForSingleObject(child,INFINITE);
            }
            BO1_Trace(status==WAIT_OBJECT_0 ? "peer stopped" : "peer wait failed");
        }
        closeHandle(child);
    }
    void layout(LONG mode) {
        HWND w=g_wv.hWnd;
        if (!w || mode==Parked) return;
        MONITORINFO info{sizeof(info)};
        if (!GetMonitorInfoW(MonitorFromWindow(w,MONITOR_DEFAULTTONEAREST),&info)) return;
        RECT r=info.rcMonitor;
        DWORD style=mode ? WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX : WS_POPUP;
        if (mode) {
            RECT area=info.rcWork;
            int width=r.right-r.left,height=r.bottom-r.top;
#ifdef BO1_LOCAL_MODULES
            if (cls.vidConfig.displayWidth>0 && cls.vidConfig.displayHeight>0) {
                width=cls.vidConfig.displayWidth;
                height=cls.vidConfig.displayHeight;
            }
#endif
            int fit=(std::min)(MulDiv(area.right-area.left,800,width),MulDiv(area.bottom-area.top,800,height));
            RECT b{0,0,MulDiv(width,fit,1000),MulDiv(height,fit,1000)};
            if (!AdjustWindowRect(&b,style,FALSE)) return;
            int cx=b.right-b.left,cy=b.bottom-b.top;
            int x=(area.left+area.right-cx)/2,y=(area.top+area.bottom-cy)/2;
            r={x,y,x+cx,y+cy};
        }
        LONG old=GetWindowLongW(w,GWL_STYLE);
        SetLastError(0);
        if (!SetWindowLongW(w,GWL_STYLE,(old & ~(WS_POPUP|WS_OVERLAPPEDWINDOW))|style) && GetLastError()) return;
        const bool normal=mode==Window && !N4_BackgroundTest();
        if (!SetWindowPos(w,normal ? HWND_NOTOPMOST : nullptr,r.left,r.top,r.right-r.left,r.bottom-r.top,
                SWP_NOACTIVATE|(normal ? 0 : SWP_NOZORDER)|SWP_FRAMECHANGED)) {
            SetWindowLongW(w,GWL_STYLE,old);
            BO1_Emergency("layout failed");
            return;
        }
    }
    void changeDisplay(LONG mode) {
#ifdef BO1_LOCAL_MODULES
        if (read(applied)==mode && !cleanMenu && (!r_fullscreen ||
            mode==Parked || r_fullscreen->current.enabled==(mode==Full))) return;
        if (!Sys_IsDatabaseReady()) return;
        if (mode!=Parked && r_fullscreen && r_fullscreen->current.enabled!=(mode==Full)) {
            Dvar_SetBool(const_cast<dvar_s*>(r_fullscreen),mode==Full);
            dvar_modifiedFlags|=1u;
        }
        if (read(applied)==mode && !cleanMenu) return;
        InterlockedExchange(&requested,mode);
        if (read(applied)!=mode) BO1_Trace("display change");
        CL_Vid_Restart_f();
        if (cleanMenu && mode!=Parked) {
            BO1_ResetFrontend();
            cleanMenu=false;
            BO1_Trace("frontend ready");
        }
#endif
    }
    bool foreground(DWORD id) {
        if (N4_BackgroundTest()) return true;
        DWORD pid=0;
        GetWindowThreadProcessId(GetForegroundWindow(),&pid);
        return pid==id;
    }
    void request() {
        if (read(physicalExclusive)) return;
        if (!pending || read(page->retiring) || !read(page->ready[other]) || read(page->owner)!=me ||
            read(page->wanted)!=me || !foreground(page->pid[me])) return;
        if (!N4_BackgroundTest()) AllowSetForegroundWindow(page->pid[other]);
        pending=false;
#ifdef BO1_LOCAL_MODULES
        bo1pad::stopFeedback();
        InterlockedExchange(&page->inputDevice,bo1pad::handoffPad());
#endif
        page->requestedAt=GetTickCount();
        BO1_Trace("dispatch");
        InterlockedExchange(&page->wanted,other);
        SetEvent(wake[other]);
    }
    void standby() {
        // Do not start a new Com_Frame or wait on GPU fences in an idle menu.
        HANDLE handles[]={wake[me],me ? parent : child};
        BO1_Trace("standby");
        while (!read(page->closing) && !(me && read(page->retiring)) && read(page->owner)!=me && read(page->wanted)==other) {
            DWORD result=MsgWaitForMultipleObjects(2,handles,FALSE,500,QS_ALLINPUT);
            if (result==WAIT_OBJECT_0+1 || result==WAIT_FAILED) break;
            MSG msg;
            while (PeekMessageA(&msg,nullptr,0,0,PM_REMOVE)) {
                if (msg.message==WM_QUIT) { InterlockedExchange(&page->closing,1); break; }
                TranslateMessage(&msg);
                DispatchMessageA(&msg);
            }
        }
#ifdef BO1_LOCAL_MODULES
        // Do not feed the time spent waiting in the other mode into this frame.
        Com_ResetFrametime();
#endif
        BO1_Trace("awake");
    }
    void frame() {
        if (!page || quitting) return;
        // Let the story frontend complete its own startup first. An early
        // manual selection may already have started the only allowed child.
        if (!me && !preloadChecked && read(page->ready[0]) && !read(page->closing)) {
            preloadChecked=true;
            preload();
        }
        if (me && !read(page->ready[1])) {
            const DWORD now=GetTickCount();
            if (now-DWORD(read(page->bootPulse))>=250)
                InterlockedExchange(&page->bootPulse,LONG(now));
            if (N4_BackgroundTest() && std::getenv("BO1_QA_STALL") &&
                !InterlockedExchange(&page->simulatedHang,1)) {
                BO1_Trace("QA stalled preload");
                Sleep(35000);
            }
        }
    checkPeer:
        if (me && read(page->retiring) && !read(page->closing) && read(page->owner)==0) {
            quitting=true;
            BO1_Trace("MP retiring");
            Cbuf_InsertText(0,"quit\n");
            return;
        }
        if (read(page->closing) || (me && WaitForSingleObject(parent,0)!=WAIT_TIMEOUT)) {
            quitting=true;
            BO1_Trace("peer exit");
            Cbuf_InsertText(0,"quit\n");
            return;
        }
        if (!me && child && WaitForSingleObject(child,0)!=WAIT_TIMEOUT) {
            if (read(page->retiring) && read(page->owner)==0) {
                closeHandle(child);
                InterlockedExchange(&page->ready[1],0);
                InterlockedExchange(&page->retiring,0);
                BO1_Trace("MP released");
                if (pending && !spawn()) error("MP retry failed");
                return;
            }
            const bool retry=pending && !retried && !read(page->ready[1]);
            closeHandle(child);
            InterlockedExchange(&page->ready[1],0);
            InterlockedExchange(&page->owner,0);
            InterlockedExchange(&page->wanted,0);
            if (retry) {
                retried=true;
                if (spawn()) {
                    BO1_Trace("retry MP preload");
                    waitingForFocus=false;
                    pendingSince=GetTickCount();
                    return;
                }
            }
            // Recovery must not pull the user back from another application.
#ifdef BO1_LOCAL_MODULES
            cleanMenu=true;
            BO1_ModeVolume(false);
#endif
            error("MP closed unexpectedly");
        }
        if (read(page->owner)==me) {
            if (read(page->ready[me]) && foreground(page->pid[me])) {
                if (pending && read(physicalExclusive)) changeDisplay(Parked);
                else if (!pending && read(page->wanted)==me &&
                         (me || !child || read(page->ready[other]) || read(page->windowed)==Window))
                    changeDisplay(read(page->windowed));
            }
            if (read(page->wanted)==other && GetTickCount()-page->requestedAt>3500 &&
                InterlockedCompareExchange(&page->wanted,me,other)==other) {
                SetEvent(wake[other]);
                error("handoff timeout");
            }
        }
        if (!cleanMenu) BO1_BridgeUI();
        if (pending) {
            const DWORD now=GetTickCount();
            bool focused=foreground(page->pid[me]);
            if (!me && retried && N4_BackgroundTest() && std::getenv("BO1_QA_FOCUS") &&
                now-pendingSince>=1500 && now-pendingSince<14000) focused=false;
            if (!focused) {
                if (!waitingForFocus) {
                    waitingForFocus=true;
                    focusLostAt=now;
                    BO1_Trace("selection paused outside game");
                }
            } else {
                if (waitingForFocus) {
                    pendingSince+=now-focusLostAt;
                    waitingForFocus=false;
                    BO1_Trace("selection resumed");
                }
                if (read(page->ready[other]) && !read(page->retiring) && !read(physicalExclusive)) request();
                else if (!me && !read(page->retiring) && !retried && !read(page->ready[1]) &&
                         cancelFrozenBoot(15000)) return;
                else if (now-pendingSince>45000) {
                    // A loader retired by the watchdog can still be releasing its
                    // last handles. Do not cancel the one pending retry during
                    // this race with the process-exit check above.
                    if (!me && child && !retried && read(page->bootGuard)==2 &&
                        now-pendingSince<50000) return;
                    // Slow disk / asset loads may cross 45 s despite reaching
                    // new milestones. Keep the absolute cap and never extend a
                    // ready peer, a handoff, a dead process or a silent loader.
                    if (!me && child && !read(page->ready[1]) && !read(page->retiring) &&
                        read(page->wanted)==0 && now-pendingSince<90000 &&
                        WaitForSingleObject(child,0)==WAIT_TIMEOUT &&
                        GetTickCount()-DWORD(read(page->bootPulse))<15000) return;
                    BO1_CancelPending();
                    error("timeout preparing menu");
                }
            }
        }
        if (read(page->wanted)==me && read(page->owner)!=me) {
            if (me && N4_BackgroundTest()) {
                static bool delayed=false;
                const char* test=std::getenv("BO1_MENU_TRACE");
                if (!delayed && test && !std::strcmp(test,"timeout")) {
                    delayed=true;
                    Sleep(4200);
                    goto checkPeer;
                }
            }
            // Never take focus back if the user moved to an unrelated app.
            if (foreground(page->pid[other]) || foreground(page->pid[me])) {
                if (!read(mutedWindow) && foreground(page->pid[me]) && (N4_BackgroundTest() || IsWindowVisible(g_wv.hWnd)) &&
                    InterlockedCompareExchange(&page->wanted,me+2,me)==me) {
#ifdef BO1_LOCAL_MODULES
                    BO1_LoadPreferences(false);
                    bo1pad::importProfileNames(&page->temporaryNames);
                    cleanMenu=true;
#endif
                    if (!me) InterlockedExchange(&page->retiring,1);
                    InterlockedExchange(&page->owner,me);
                    InterlockedExchange(&page->wanted,me);
#ifdef BO1_LOCAL_MODULES
                    bo1pad::resumePad(read(page->inputDevice));
                    BO1_ModeVolume(false);
#endif
                    BO1_Trace("activated");
                    SetEvent(wake[other]);
                }
            }
            if (read(page->owner)!=me && !foreground(page->pid[other]) && !foreground(page->pid[me]) &&
                GetTickCount()-page->requestedAt>500) {
                InterlockedCompareExchange(&page->wanted,other,me);
                BO1_Trace("focus cancelled");
            }
        }
        if (read(page->owner)!=me && read(page->wanted)==other) {
            if (read(page->ready[me]) && read(mutedWindow)) {
#ifdef BO1_LOCAL_MODULES
                BO1_ModeVolume(true);
#endif
                standby();
                goto checkPeer;
            }
        }
    }
}
#ifdef BO1_LOCAL_MODULES
void BO1_SaveExit() {
    bo1pad::finishProfiles();
    bo1pad::closeDevices(!BO1_Standby());
    using namespace LocalModes;
    if (!page) return;
    if (me && read(page->retiring) && !read(page->closing) && read(page->owner)==0) {
        // Recheck any late sample accepted after the handoff.
        bool saved=bo1pad::flushProfiles();
        for(int n=0;!saved && n<2;++n){Sleep(40);saved=bo1pad::flushProfiles();}
        if(!saved)BO1_Emergency("profile save pending on retirement");
        InterlockedExchange(&page->saved[1],saved?1:-1);
        SetEvent(wake[0]);
        return;
    }
    if (me && InterlockedCompareExchange(&page->bootGuard,1,0)==2) return;
    InterlockedExchange(&page->closing,1);
    SetEvent(wake[other]);
    BO1_Trace("saving exit");
    bool complete=false;
    for (int attempt=0;attempt<3 && !complete;++attempt) {
        if (attempt) Sleep(40);
        BO1Store::committed=false;
        dvar_modifiedFlags|=1u;
        Com_WriteConfiguration(0);
        complete=bo1pad::flushProfiles() && BO1Store::committed;
#ifdef KISAK_MP
        if (LiveStorage_OfflineStatsReady(0) && !LiveStorage_SaveOfflineStats(0)) complete=false;
#endif
    }
    if(complete)BO1_Trace("saved exit");else BO1_Emergency("save exit failed");
    InterlockedExchange(&page->saved[me],complete ? 1 : -1);
    SetEvent(wake[other]);
    HANDLE peer=me ? parent : child;
    if (peer) {
        const DWORD start=GetTickCount();
        HANDLE handles[]={wake[me],peer};
        while (!read(page->saved[other]) && GetTickCount()-start<1500) {
            DWORD result=WaitForMultipleObjects(2,handles,FALSE,100);
            if (result==WAIT_FAILED || result==WAIT_OBJECT_0+1) break;
        }
        BO1_Trace(read(page->saved[other])==1 ? "peer saved" : "peer save unconfirmed");
    }
}
int BO1_DisplayHz() {
    // Read the active display only on transitions, never poll the driver per frame.
    using namespace LocalModes;
    static int hz=60;
    if (!refreshDirty || !InterlockedExchange(&refreshDirty,0)) return hz;
    MONITORINFOEXA info{};
    info.cbSize=sizeof(info);
    DEVMODEA mode{};
    mode.dmSize=sizeof(mode);
    auto target=MonitorFromWindow(g_wv.hWnd,MONITOR_DEFAULTTONEAREST);
    if (GetMonitorInfoA(target,&info) &&
        EnumDisplaySettingsA(info.szDevice,ENUM_CURRENT_SETTINGS,&mode) &&
        mode.dmDisplayFrequency>=20 && mode.dmDisplayFrequency<=1000) {
        hz=int(mode.dmDisplayFrequency);
    }
    return hz;
}
bool BO1_WindowKey(unsigned message,unsigned key,unsigned bits) {
    using namespace LocalModes;
    if (message==WM_DISPLAYCHANGE || message==WM_EXITSIZEMOVE || message==WM_CREATE) {
        extern void BO1_RefreshOutput();
        BO1_RefreshOutput();
        InterlockedExchange(&refreshDirty,1);
    }
    if (!page || read(page->owner)!=me) return false;
    bool close=message==WM_CLOSE || (message==WM_SYSCOMMAND && (key&0xfff0)==SC_CLOSE);
    if (!close) {
        if (!(bits & (1u<<29)) || (GetKeyState(VK_CONTROL)&0x8000)) return false;
        if (message==WM_SYSCHAR) return key==VK_RETURN;
        if (message!=WM_SYSKEYDOWN && message!=WM_KEYDOWN) return false;
        if (key!=VK_F4 && key!=VK_RETURN) return false;
        if (bits & (1u<<30)) return true;
        if (key==VK_RETURN) {
            InterlockedXor(&page->windowed,1);
            return true;
        }
    }
    if (!InterlockedExchange(&page->closing,1)) {
        SetEvent(wake[other]);
        BO1_Trace("close requested");
    }
    return true;
}
#endif
namespace NexoSmaa { void updateLimit(); }
void BO1_WindowFrame() {
    using namespace LocalModes;
    HWND w=g_wv.hWnd;
    if (!page || !w || !read(page->ready[me]) || read(page->closing) ||
        GetWindowThreadProcessId(w,nullptr)!=GetCurrentThreadId()) return;
    NexoSmaa::updateLimit();
    const bool owner=read(page->owner)==me;
    if (owner && InterlockedExchange(&layoutPending,0)) layout(read(applied));
    const LONG wanted=read(page->wanted);
    if (wanted>=2) return; // handoff commit
    if (!owner && wanted==other) {
        if (!read(mutedWindow)) {
            if (!N4_BackgroundTest()) ShowWindow(w,SW_HIDE);
            InterlockedExchange(&mutedWindow,1);
        }
        return;
    }
    if (!owner && !foreground(page->pid[other]) && !foreground(page->pid[me])) return;
    if (read(mutedWindow)) {
        layout(read(page->windowed));
        BO1_Trace("activating");
        if (!N4_BackgroundTest()) ShowWindow(w,SW_SHOWNOACTIVATE);
        InterlockedExchange(&mutedWindow,0);
    }
    if (!owner && !N4_BackgroundTest() && foreground(page->pid[other]) && read(page->wanted)==me)
        SetForegroundWindow(w);
}
bool BO1_Local() { return LocalModes::page!=nullptr; }
#ifdef BO1_LOCAL_MODULES
// Signal only completed startup milestones or a responsive loader message pump.
// Never extend an unresponsive child or a handoff already in progress.
void BO1_DisplayBootProgress() {
    using namespace LocalModes;
    if(page && me && !read(page->ready[1]) && !read(page->bootGuard) && !read(page->closing) && !read(page->retiring))
        InterlockedExchange(&page->bootPulse,LONG(GetTickCount()));
}
bool BO1_Closing() {
    using namespace LocalModes;
    return page && read(page->closing)!=0;
}
bool BO1_ParkedMenu() {
    using namespace LocalModes;
    return page && read(page->ready[me]) && read(page->owner)!=me &&
        read(page->wanted)==other;
}
#include "bo1_prefs.inl"
bool BO1_Transition() {
    using namespace LocalModes;
    return page && read(page->wanted)!=read(page->owner);
}
void BO1_MenuVideo(bool fullscreen) {
    using namespace LocalModes;
    if (!page || read(page->owner)!=me || read(requested)==Parked) return;
    InterlockedExchange(&page->windowed,!fullscreen);
    InterlockedExchange(&requested,fullscreen ? Full : Window);
}
bool BO1_ResetPending() {
    using namespace LocalModes;
    return page && read(requested)!=read(applied);
}
bool BO1_DisplayReady() {
    using namespace LocalModes;
    return page && read(page->ready[me]) && !read(layoutPending) &&
           read(applied)==read(page->windowed) && !BO1_ResetPending();
}
bool BO1_Exclusive() {
    using namespace LocalModes;
    return page && read(requested)==Full && !N4_BackgroundTest();
}
void BO1_DisplayReset(bool failed, bool exclusive) {
    using namespace LocalModes;
    if (!page) return;
    InterlockedExchange(&physicalExclusive,exclusive);
    InterlockedExchange(&refreshDirty,1);
    if (failed) {
        InterlockedExchange(&page->windowed,Window);
        InterlockedExchange(&requested,Window);
        BO1_Trace("exclusive unavailable");
    }
    LONG mode=read(requested);
    InterlockedExchange(&applied,mode);
    if (GetWindowThreadProcessId(g_wv.hWnd,nullptr)==GetCurrentThreadId()) layout(mode);
    else InterlockedExchange(&layoutPending,1);
    BO1_Trace(mode==Parked ? "display parked" : mode==Window ? "windowed" :
              N4_BackgroundTest() ? "fullscreen QA" : exclusive ? "fullscreen" : "fullscreen desktop");
}
#endif
void BO1_Preload() { LocalModes::preload(); }
void BO1_CancelPending() {
    using namespace LocalModes;
    if (!me && page && pending && child && read(page->owner)==0 && read(page->wanted)==0) {
        InterlockedExchange(&page->retiring,1);
        SetEvent(wake[1]);
    }
    pending=false;
}
bool BO1_Standby() {
    using namespace LocalModes;
    return page && read(page->owner)!=me;
}
#ifdef BO1_LOCAL_MODULES
void BO1_Emergency(const char *code) {
    if(!code || !*code)return;
    // Keep diagnostics useful without persisting player text, links, paths
    // or network metadata. Compare and de-duplicate canonical static codes.
    static constexpr const char *allowed[]={
        "engine-fatal","script-drop","engine-drop","profile-name-rejected",
        "checkpoint-save-failed","checkpoint-not-on-disk","checkpoint-client-timeout",
        "checkpoint-invalid","checkpoint-incompatible","checkpoint-restore-failed",
        "MP retry failed","MP closed unexpectedly","handoff timeout","timeout preparing menu",
        "profile flush failed","profile save pending on retirement","save exit failed",
        "config damaged, originals preserved","layout failed",
        "preferences migration failed","preferences write failed"
    };
    const char *safe="internal-error";
    for(const auto entry:allowed)if(!std::strcmp(entry,code)){safe=entry;break;}
    code=safe;
    if(N4_BackgroundTest()){BO1_Trace(code);return;}
    // No worker, polling or disk writes on the successful path. Bound both
    // error bursts and disk usage. Never record free-form server messages.
    static volatile LONG busy=0;
    if(InterlockedCompareExchange(&busy,1,0))return;
    struct Release {~Release(){InterlockedExchange(&busy,0);}} release;
    static DWORD last=0;
    static const char *previous=nullptr;
    const DWORD now=GetTickCount();
    if(previous && (now-last<1000u || (previous==code && now-last<30000u)))return;
    previous=code;last=now;
    const auto *home=BO1_Home();
    if(!home || !*home)return;
    char path[MAX_PATH]{};
    const int n=snprintf(path,sizeof path,"%s\\Registros",home);
    if(n<=0 || n>=MAX_PATH-32 || (!CreateDirectoryA(path,nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS))return;
    // Pin the log directory while opening the append target. Never follow
    // a junction or write through an alias to a different file.
    struct Handle {
        HANDLE h;
        ~Handle(){if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}
        bool regular(bool directory,BY_HANDLE_FILE_INFORMATION &info) const {
            return h!=INVALID_HANDLE_VALUE && GetFileType(h)==FILE_TYPE_DISK &&
                GetFileInformationByHandle(h,&info) &&
                !(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT) &&
                !!(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)==directory &&
                (directory || info.nNumberOfLinks==1);
        }
    };
    Handle dir{CreateFileA(path,FILE_TRAVERSE|FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,
        nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_BACKUP_SEMANTICS,nullptr)};
    BY_HANDLE_FILE_INFORMATION info{};
    if(!dir.regular(true,info))return;
#ifdef KISAK_SP
    strcat_s(path,"\\emergencia-sp.log");
#else
    strcat_s(path,"\\emergencia-mp.log");
#endif
    SYSTEMTIME t{};GetLocalTime(&t);
    char line[128]{};
    const int bytes=snprintf(line,sizeof line,"%04u-%02u-%02u %02u:%02u:%02u %s\n",
        t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,code);
    if(bytes<=0 || bytes>=int(sizeof line))return;
    for(int attempt=0;attempt<2;++attempt){
        Handle file{CreateFileA(path,FILE_APPEND_DATA|FILE_READ_ATTRIBUTES,
            FILE_SHARE_READ,nullptr,attempt?CREATE_NEW:OPEN_ALWAYS,FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
        if(!file.regular(false,info))return;
        if(!info.nFileSizeHigh && info.nFileSizeLow<=64*1024-DWORD(bytes)){
            DWORD written{};
            WriteFile(file.h,line,DWORD(bytes),&written,nullptr);
            return;
        }
        if(attempt)return;
        CloseHandle(file.h);file.h=INVALID_HANDLE_VALUE;
        char backup[MAX_PATH]{};
        strcpy_s(backup,path);strcat_s(backup,".bak");
        const DWORD flags=GetFileAttributesA(backup);
        if(flags!=INVALID_FILE_ATTRIBUTES && flags&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))return;
        if(!MoveFileExA(path,backup,MOVEFILE_REPLACE_EXISTING))return;
    }
}
#endif
void BO1_Trace(const char *event) {
    using namespace LocalModes;
    if (!page) return;
    const char *log=me ? "puente-mp.log" : "puente-sp.log";
#ifdef BO1_LOCAL_MODULES
    if(!N4_BackgroundTest())return;
#endif
    if (auto *fp=std::fopen(log,"a")) {
        LARGE_INTEGER counter, frequency;
        QueryPerformanceCounter(&counter);
        QueryPerformanceFrequency(&frequency);
        std::fprintf(fp,"%lu %.3f %s\n",GetCurrentProcessId(),
            1000.0*counter.QuadPart/frequency.QuadPart,event);
        std::fclose(fp);
    }
}
void BO1_MenuReady() {
    using namespace LocalModes;
    if (me && page && InterlockedCompareExchange(&page->bootGuard,1,0)==2) return;
    if (page && !InterlockedExchange(&page->ready[me],1)) BO1_Trace("ready");
}
bool BO1_Switch() {
    using namespace LocalModes;
    if (!page) return false;
    if (read(page->closing) || read(page->owner)!=me || pending || read(page->wanted)!=me) return true;
    BO1_Trace("select");
#ifdef BO1_LOCAL_MODULES
    if ((dvar_modifiedFlags & 1) || !BO1Store::committed) {
        BO1Store::committed=false;
        dvar_modifiedFlags|=1u;
        Com_WriteConfiguration(0);
    }
    if (!bo1pad::flushProfiles() || !BO1Store::committed || !BO1_SavePreferences()
#ifdef KISAK_MP
        || (LiveStorage_OfflineStatsReady(0) && !LiveStorage_SaveOfflineStats(0))
#endif
    ) {
        dvar_modifiedFlags|=1u;
        error("profile flush failed");
        return true;
    }
    // Ownership passes at the interlocked wanted/owner handoff. The
    // hidden preload never consumes this array while the owner writes it.
    bo1pad::exportProfileNames(page->temporaryNames);
    BO1_Trace("handoff saved");
#endif
    if (!me && !child && !spawn()) { error("MP retry failed"); return true; }
    fail=false;
    retried=false;
    waitingForFocus=false;
    pending=true;
    pendingSince=GetTickCount();
    request();
    return true;
}
bool BO1_LoadingMode() {
    using namespace LocalModes;
    return page && !read(page->closing) && read(page->owner)==me && (pending || read(page->wanted)!=me);
}
const char *BO1_Message() {
    using namespace LocalModes;
    if (!page || read(page->owner)!=me) return nullptr;
    if (fail && GetTickCount()-showError<8000)
    {
#ifdef BO1_LOCAL_MODULES
        const char *key = lostMP ? "NEXO_MP_CLOSED" : "NEXO_LOCAL_START_FAILED";
        if (const char *text = LocalLanguage::lookup(key, false))
            return text;
#endif
        return lostMP ? "Multiplayer closed unexpectedly. You can reopen it."
                      : "Could not start local mode. Try again.";
    }
    return nullptr;
}
