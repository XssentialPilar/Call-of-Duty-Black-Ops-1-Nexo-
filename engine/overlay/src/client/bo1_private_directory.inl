#include <client/bo1_lan_engine.inl>

// Windows rooms use a single private transport. Do not start a second
// browser, publish a room or register public matchmaking console commands.
// Retain the engine hook signatures for stock menu and lifecycle call sites.
void Directory_BeforeConfigWrite()
{
    for (const auto *name : {"bo1_directory", "bo1_directory_compat", "bo1_directory_name",
                             "bo1_directory_enabled", "bo1_directory_relay", "bo1_directory_force_relay"})
        if (auto *dvar = const_cast<dvar_s *>(Dvar_FindVar(name)))
            dvar->flags &= ~1;
}
void Directory_Init()
{
    _Dvar_RegisterBool("bo1_directory_publish", false, 0, "Reserved for legacy configs");
    Dvar_SetBoolByName("bo1_directory_publish", false);
    Directory_BeforeConfigWrite();
}
void Directory_Frame()
{
    static bool running = false;
    if (running) return;
    running = true;
    struct Guard { ~Guard() { running = false; } } guard;
    NexoLan::frame();
}
bool Directory_Packet(const netadr_t &from, const unsigned char *bytes, int size)
{
    if (!bytes || size < 4) return false;
    if (from.type == NA_IP && size == int(NexoLan::RoomPacket{}.size()) &&
        NexoLan::roomPacket(from.ip, (unsigned short)BigShort(from.port), bytes, size)) return true;
    // Discard obsolete directory frames without forwarding them to the game.
    return !std::memcmp(bytes, "T5P1", 4) ||
           (size >= 6 && (!std::memcmp(bytes, "T5RB1 ", 6) ||
                          !std::memcmp(bytes, "T5RA1 ", 6) ||
                          !std::memcmp(bytes, "T5IX1 ", 6)));
}
bool Directory_HandleControllerKey(int, UiContext *, menuDef_t *, int) { return false; }
const char *Directory_BrowserMenu(const char *name) { return name; }
bool Directory_PopulateServers(int, int) { return false; }
void Directory_TransportReset() {}
bool Directory_Refresh(int) { return false; }
void Directory_CancelRefresh() {}
void Directory_CancelJoin() {}
void Directory_ConnectionStarted(const char *) {}
bool Directory_IsRow(int, int) { return false; }
bool Directory_Source(int) { return false; }
bool Directory_UpdateBrowserCounts() { return false; }
bool Directory_Join(int, int) { return false; }
bool Directory_PromptJoinPassword(int, int) { return false; }
bool Directory_AcceptJoinPassword() { return false; }
bool Directory_HasPasswordPrompt() { return false; }
void Directory_CancelJoinPassword() {}
const char *Directory_Status() { return ""; }
