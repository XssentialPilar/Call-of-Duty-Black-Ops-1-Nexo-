#pragma once
#if defined(BO1_LOCAL_MODULES) && defined(_WIN32)
#include "bo1_languages.h"
#include <windows.h>

// These are also used before font creation and under low-memory conditions.
// Do not require heap allocations, conversion through the system ANSI code
// page or the renderer. Preserve legacy non-UTF8 localization.txt values.
static inline bool BO1_LocaleWide(const char *utf8,wchar_t *dst,int capacity){
    return utf8 && MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,utf8,-1,dst,capacity)>0;
}
static inline int BO1_LocaleDialog(HWND owner,const char *text,const char *title,UINT kind){
    wchar_t body[4096],caption[512];
    if(BO1_LocaleWide(text,body,4096) && BO1_LocaleWide(title,caption,512))
        return MessageBoxW(owner,body,caption,kind);
    return MessageBoxA(owner,text,title,kind);
}
static inline const char *BO1_RemoteDesktopWarning(){
    if(const auto *s=LocalLanguage::systemText("WIN_REMOTE_DESKTOP"))return s;
    return "The game cannot run over a Remote Desktop connection.";
}
#else
#define BO1_LocaleDialog MessageBoxA
#define BO1_RemoteDesktopWarning() "The game cannot run over a Remote Desktop connection."
#endif
