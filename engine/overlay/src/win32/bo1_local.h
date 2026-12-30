#pragma once
#ifdef BO1_LOCAL_MODULES
bool BO1_WindowKey(unsigned message, unsigned key, unsigned bits);
int BO1_DisplayHz();
void BO1_ModeVolume(bool muted);
bool BO1_ResetPending();
bool BO1_DisplayReady();
bool BO1_Exclusive();
void BO1_DisplayReset(bool failed, bool exclusive);
const char *BO1_Home();
void BO1_ImportProgress();
bool BO1_CommitConfig();
void BO1_LoadPreferences(bool boot);
bool BO1_SavePreferences();
void BO1_SaveExit();
void BO1_ResetFrontend();
void BO1_ResetPointer();
void BO1_MenuNotice(bool privateParty);
// Only constant diagnostic codes. Never pass a name, userinfo or packet.
void BO1_Emergency(const char *code);
bool BO1_Transition();
void BO1_MenuVideo(bool fullscreen);
#endif

#if defined(_WIN32) && defined(KISAK_EXPERIMENTAL_SPLITSCREEN) && !defined(KISAK_NX)
#define BO1_LOCAL_PC 1
bool BO1_Local();
void BO1_WindowFrame();
bool BO1_Standby();
bool BO1_Switch();
void BO1_CancelPending();
const char *BO1_Message();
bool BO1_LoadingMode();
void BO1_MenuReady();
void BO1_Preload();
void BO1_BridgeUI();
void BO1_Trace(const char *event);
void BO1_CaptureMenu(const char *tag);
#else
inline bool BO1_Local() { return false; }
inline bool BO1_Standby() { return false; }
inline bool BO1_Switch() { return false; }
inline void BO1_CancelPending() {}
inline const char *BO1_Message() { return nullptr; }
inline bool BO1_LoadingMode() {return false;}
#endif
