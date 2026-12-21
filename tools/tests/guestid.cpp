#include "../../engine/overlay/src/client/bo1_guestid.h"
#include <cassert>
#include <cstring>
#include <cstdio>

int main() {
    using namespace NexoLan;
    static_assert(maxName == 20 && limit(false) == 18 && limit(true) == 4);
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
