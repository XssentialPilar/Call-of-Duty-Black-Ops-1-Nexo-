#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cwchar>
#include <cstring>
#include "bo1_images.h"
#include "bo1_locale_api.h"
#include "../client/bo1_network_version.h"
#include "bo1_startup.h"

// One PC entry point. Each process owns just one engine and its C runtime.
// Modules are never unloaded during a game, including during shutdown.
int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR args, int show)
{
    if(!NexoImages::harden())return 4;
    wchar_t path[MAX_PATH]{};
    const DWORD n=GetModuleFileNameW(nullptr,path,MAX_PATH);
    if (!n || n>=MAX_PATH) return 1;
    auto *slash=std::wcsrchr(path,L'\\');
    if (!slash) return 1;
    *slash=0;
    if (!SetCurrentDirectoryW(path)) return 1;
    wchar_t bink[MAX_PATH]{};
    if(_snwprintf_s(bink,MAX_PATH,_TRUNCATE,L"%s\\binkw32.dll",path)<0)return 1;
    // A test process may verify imports and ABI without entering the game.
    // It follows the exact normal path, including all integrity checks.
    const bool checkMP=!std::strcmp(args,"--verify-engine-mp");
    const bool verify=checkMP || !std::strcmp(args,"--verify-engine-story");
    if(verify && !GetEnvironmentVariableW(L"BO1_N4_QA",nullptr,0))return 4;
    const bool mp=checkMP || !std::strncmp(args,"--local-peer ",13);
    // Put the local client's private imports next to its modules. The working
    // directory remains the game root for main, zone, video and localization.
    // The stable entry point may have a different name on disk.
    if (wcscat_s(path,L"\\NexoBO1")) return 1;
    NexoImages::VerifiedFiles verified;
    if(!verified.open(path) || !verified.loadRuntime(path)){
        if(!GetEnvironmentVariableW(L"BO1_N4_QA",nullptr,0))
            MessageBoxW(nullptr,NexoStartup::recovery().integrity,L"NEXO BO1",MB_OK|MB_ICONERROR);
        return 5;
    }
    if(!SetEnvironmentVariableW(L"NEXO_VERIFIED_AUDIO",verified.spatialOK?L"1":L"0"))return 5;
    if(!std::strcmp(args,"--verify-audio") && GetEnvironmentVariableW(L"BO1_N4_QA",nullptr,0))
        return verified.spatialOK?0:6;
    const NexoLocale::Provider *languages=nullptr;
    if(verified.languagesOK){
        wchar_t provider[MAX_PATH]{};
        if(_snwprintf_s(provider,MAX_PATH,_TRUNCATE,L"%s\\BO1-Languages.dll",path)>=0){
            // This module imports only Windows components.
            HMODULE lib=LoadLibraryExW(provider,nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
            auto get=lib?reinterpret_cast<NexoLocale::Connect>(GetProcAddress(lib,"NexoLanguages_v1")):nullptr;
            const auto *api=get?get(NexoLocale::version):nullptr;
            if(NexoLocale::accept(api))languages=api;
        }
    }
    if(!std::strcmp(args,"--verify-languages") && GetEnvironmentVariableW(L"BO1_N4_QA",nullptr,0)){
        if(!languages)return 7;
        const bool valid=languages->verified()!=0;
        languages->shutdown();
        return valid?0:8;
    }
    if(languages){
        languages->maps(0,1,0);
        languages->voiceMask(1);
        languages->refresh(1);
    }
    const wchar_t *module=mp ? L"\\BO1-Multiplayer.dll" : L"\\BO1-Story.dll";
    if (std::wcslen(path)+std::wcslen(module)>=MAX_PATH) return 1;
    wcscat_s(path,module);
    // Bink belongs to the player's installation and is not one of NEXO's
    // hashed DLLs. Resolve this single dependency explicitly, instead of
    // trusting every DLL next to the executable for every engine import.
    NexoImages::PinnedPath video;
    HMODULE image=video.open(bink,false) &&
        video.loaded(LoadLibraryExW(bink,nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32))
        ? LoadLibraryExW(path,nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32) : nullptr;
    using Entry=int (__cdecl *)(HINSTANCE,char*,int,const NexoLocale::Provider *);
    auto run=image ? reinterpret_cast<Entry>(GetProcAddress(image,"BO1_RunLocal")) : nullptr;
    using Version=unsigned (__cdecl *)();
    auto version=image ? reinterpret_cast<Version>(GetProcAddress(image,"BO1_RuntimeVersion")) : nullptr;
    if (!run || !version || version()!=(NexoVersion::release | (mp?2u:1u))) {
        if (!mp && !GetEnvironmentVariableW(L"BO1_N4_QA",nullptr,0))
            MessageBoxW(nullptr,NexoStartup::recovery().startup,L"NEXO BO1",MB_OK|MB_ICONERROR);
        return 3;
    }
    const int result=verify ? 0 : run(instance,args,show,languages);
    if(languages)languages->shutdown();
    return result;
}
