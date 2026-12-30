#pragma once
#include "bo1_lan_protocol.h"

namespace NexoLan::GuestId {
// The ID belongs to an occupied server seat, never to a saved profile or
// an index in the browser's compact list. The wire name comparison ignores
// ASCII case, so reserve folded spellings of all issued numbers as well.
inline bool numbered(const char *name) {
    if (!name || std::strlen(name) != 7 || name[4] != '-' ||
        name[5] < '0' || name[5] > '9' || name[6] < '0' || name[6] > '9')
        return false;
    constexpr char prefix[] = "NEXO";
    for (int i = 0; i < 4; ++i)
        if (name[i] != prefix[i] && name[i] != prefix[i] + ('a' - 'A'))
            return false;
    const int n = (name[5] - '0') * 10 + name[6] - '0';
    return n >= 1 && n <= limit(false);
}

// Use the alias deliberately chosen for the local game, never a Steam,
// Windows or public directory account name. Manual LAN entry stays empty
// when unset. Automatic link entry retains the numbered guest fallback.
inline const char *suggested(const char *profile, bool link, bool anonymous = false) {
    if (!anonymous && validName(profile) && !numbered(profile))
        return profile;
    return link ? "NEXO" : "";
}

inline const char *assigned(const char *requested, int serverSlot, char (&scratch)[maxName + 1]) {
    if (!requested || serverSlot < 0 || serverSlot >= limit(false) ||
        (std::strcmp(requested, "NEXO") != 0 && !numbered(requested)))
        return requested;
    const int id = serverSlot + 1;
    std::memcpy(scratch, "NEXO-00", 8);
    scratch[5] = static_cast<char>('0' + id / 10);
    scratch[6] = static_cast<char>('0' + id % 10);
    return scratch;
}
}
