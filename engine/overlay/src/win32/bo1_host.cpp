#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cwchar>
#include <cstring>
#include "bo1_images.h"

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
    const bool mp=!std::strncmp(args,"--local-peer ",13);
    // Put the local client's private imports next to its modules. The working
    // directory remains the game root for main, zone, video and localization.
    // The stable entry point may have a different name on disk.
    if (wcscat_s(path,L"\\NexoBO1")) return 1;
    NexoImages::VerifiedFiles verified;
    if(!verified.open(path)){
        if(!GetEnvironmentVariableW(L"BO1_N4_QA",nullptr,0))
            MessageBoxW(nullptr,L"Unable to verify the NexoBO1 libraries. Close the game and repair this installation with the matching NEXO installer.",
                        L"NEXO BO1",MB_OK|MB_ICONERROR);
        return 5;
    }
    if(!SetEnvironmentVariableW(L"NEXO_VERIFIED_AUDIO",verified.spatialOK?L"1":L"0"))return 5;
    if(!std::strcmp(args,"--verify-audio") && GetEnvironmentVariableW(L"BO1_N4_QA",nullptr,0))
        return verified.spatialOK?0:6;
    const wchar_t *module=mp ? L"\\BO1-Multiplayer.dll" : L"\\BO1-Story.dll";
    if (std::wcslen(path)+std::wcslen(module)>=MAX_PATH) return 1;
    wcscat_s(path,module);
    const DWORD flags=LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_APPLICATION_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32;
    HMODULE image=LoadLibraryExW(path,nullptr,flags);
    using Entry=int (__cdecl *)(HINSTANCE,char*,int);
    auto run=image ? reinterpret_cast<Entry>(GetProcAddress(image,"BO1_RunLocal")) : nullptr;
    using Version=unsigned (__cdecl *)();
    auto version=image ? reinterpret_cast<Version>(GetProcAddress(image,"BO1_RuntimeVersion")) : nullptr;
    if (!run || !version || version()!=(mp?0x01030C02u:0x01030C01u)) {
        if (!mp && !GetEnvironmentVariableW(L"BO1_N4_QA",nullptr,0))
            MessageBoxW(nullptr,L"No se pudo cargar el modo local. Verifica NexoBO1 y las dependencias con el instalador.",
                        L"Call of Duty: Black Ops",MB_OK|MB_ICONERROR);
        return 3;
    }
    return run(instance,args,show);
}
