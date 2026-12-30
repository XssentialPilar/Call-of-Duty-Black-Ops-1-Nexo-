#include "../../engine/overlay/src/client/bo1_guestid.h"
#include <cassert>
#include <cstring>
#include <cstdio>

static void privateRoster(bool zm, bool link, bool anonymous) {
    using namespace NexoLan;
    const Endpoint peer{link ? 0xc0000201u : 0xc0a80110u, 3074};
    const char *const preferred = GuestId::suggested("Local_4", link, anonymous);
    assert(std::strcmp(preferred, anonymous ? "NEXO" : "Local_4") == 0);
    auto request = roomRequest(peer, 18, zm);
    // LAN discovery sends no name. The invitation query is private.
    if (link) std::memcpy(request.data() + 24, preferred, std::strlen(preferred));
    Endpoint dest{};
    char incoming[maxName + 1]{};
    assert(readRoomRequest(request.data(), request.size(), zm, dest, incoming));
    assert(dest == peer && std::strcmp(incoming, link ? preferred : "") == 0);
    RoomInfo view{};
    view.server.address = dest;
    view.server.players = 4;
    view.session = 42;
    std::strcpy(view.server.map, zm ? "zombie_theater" : "mp_nuked");
    std::strcpy(view.server.mode, zm ? "zom" : "tdm");
    const char *const expected[] = {"Host_1", "Local-2", "Player.3", anonymous ? "NEXO-04" : "Local_4"};
    std::strcpy(view.server.name, GuestId::suggested(expected[0], link));
    for (int i = 0; i < 4; ++i) {
        char scratch[maxName + 1]{};
        const char *name = i == 3 ? (link ? incoming : preferred) : GuestId::suggested(expected[i], link);
        std::strcpy(view.players[i].name, GuestId::assigned(name, i, scratch));
    }
    for (int phase = 0; phase < 4; ++phase) {
        view.inLobby = phase == 0 || phase == 3;
        view.inProgress = phase == 2;
        RoomPacket packet{};
        assert(roomResponse(view, 18, zm, packet));
        bool closed = true;
        RoomInfo received{};
        assert(readRoomResponse(packet.data(), packet.size(), zm, peer, 18, received, closed));
        assert(!closed && received.inLobby == view.inLobby && received.inProgress == view.inProgress);
        assert(received.server.players == 4 && std::strcmp(received.server.name, expected[0]) == 0);
        for (int i = 0; i < 4; ++i) assert(std::strcmp(received.players[i].name, expected[i]) == 0);
    }
}

int main() {
    using namespace NexoLan;
    static_assert(maxName == 20 && limit(false) == 18 && limit(true) == 4);
    const char *invalid[] = {nullptr, "", "NEXO-01", "nExO-18", "  Gamer", "Player^1", "123456789012345678901"};
    for (const char *alias : invalid) {
        assert(!*GuestId::suggested(alias, false));
        assert(std::strcmp(GuestId::suggested(alias, true), "NEXO") == 0);
    }
    for (bool zm : {false, true}) {
        privateRoster(zm, false, false);
        privateRoster(zm, true, false);
        privateRoster(zm, true, true);
    }
    std::puts("PASS MP and ZM private rosters: LAN, link, anonymous, four seats, match and return");
    char profile[] = "NEXO";
    char seats[limit(false)][maxName + 1]{};
    for (int slot = limit(false) - 1; slot >= 0; --slot) {
        const char *actual = GuestId::assigned(profile, slot, seats[slot]);
        char expected[21];
        std::snprintf(expected, sizeof expected, "NEXO-%02d", slot + 1);
        assert(actual == seats[slot] && validName(actual));
        assert(std::strcmp(actual, expected) == 0);
        assert(std::strcmp(profile, "NEXO") == 0);
        for (int j = slot + 1; j < limit(false); ++j)
            assert(std::strcmp(actual, seats[j]) != 0);
    }

    // Simulate a fresh userinfo, an already assigned name, and attempts to
    // claim the number of a different seat before or after its arrival.
    char result[maxName + 1]{};
    for (int slot = 0; slot < limit(false); ++slot) {
        for (int n = 0; n < limit(false); ++n) {
            for (int mask = 0; mask < 16; ++mask) {
                char request[maxName + 1]{};
                std::memcpy(request, seats[n], sizeof request);
                for (int i = 0; i < 4; ++i)
                    if (mask & (1 << i)) request[i] += 'a' - 'A';
                const char *id = GuestId::assigned(request, slot, result);
                assert(validName(id) && std::strcmp(id, seats[slot]) == 0);
            }
        }
        assert(std::strcmp(GuestId::assigned(profile, slot, result), seats[slot]) == 0);
    }
    const char *unchanged[] = {
        "Nexo", "nexo", "NEXO-1", "NEXO-00", "NEXO-19", "NEXO-01a",
        "NEXO-01 X", "NEXO.01", "NEXO_01", "NEXO-Host_1234567890", "D.P", "X"
    };
    for (const char *name : unchanged) {
        assert(validName(name));
        assert(GuestId::assigned(name, 0, result) == name);
    }
    assert(std::strlen(unchanged[9]) == maxName);
    assert(!validName("NEXO-Host_1234567890z"));
    assert(GuestId::assigned(profile, -1, result) == profile);
    assert(GuestId::assigned(profile, limit(false), result) == profile);
    assert(GuestId::assigned(nullptr, 0, result) == nullptr);
    std::puts("PASS LAN guest IDs: 18 slots, 5184 reserved spellings, stable updates and intact profiles");
}
