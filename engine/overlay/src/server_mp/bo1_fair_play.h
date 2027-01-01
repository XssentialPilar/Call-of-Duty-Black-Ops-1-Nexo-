#pragma once

#include <array>
#include <cstdint>
#include <cstring>
#include <string_view>

// Server-thread policy. Only the host clock, player state and local admission
// records decide which actions may be simulated. No process inspection,
// client-side verdicts, telemetry or permanent penalties.
namespace BO1Match::FairPlay {
using Text = std::string_view;

// Credits are measured in thousandths of a request. The simulation clock
// stops while paused and a map restart may move it back to zero.
template<unsigned Rate, unsigned Burst>
class Budget {
    unsigned credit = Burst * 1000;
    int previous = 0;
public:
    bool take(int now) noexcept {
        const auto elapsed = std::int64_t(now) - previous;
        previous = now;
        if (elapsed < 0 || elapsed * Rate >= Burst * 1000)
            credit = Burst * 1000;
        else {
            credit += unsigned(elapsed) * Rate;
            if (credit > Burst * 1000) credit = Burst * 1000;
        }
        if (credit < 1000) return false;
        credit -= 1000;
        return true;
    }
};

inline int number(Text arg, unsigned limit) noexcept {
    if (arg.empty() || arg.size() > 9) return -1;
    unsigned n = 0;
    for (char c : arg) {
        if (c < '0' || c > '9') return -1;
        n = n * 10 + unsigned(c - '0');
        if (n > limit) return -1;
    }
    return int(n);
}
inline bool clean(Text value, unsigned limit) noexcept {
    if (value.empty() || value.size() > limit) return false;
    for (unsigned char c : value)
        if (c < 32 || c == 127 || c == '"' || c == ';') return false;
    return true;
}

struct Player {
    Budget<2, 5> chat;
    Budget<12, 24> menu;
    Budget<6, 10> profile;
    Budget<4, 8> observe;
    Budget<2, 3> checksums;
    Budget<1, 2> respawn;
    Budget<12, 36> voice;
    Budget<500, 96> think;

    // Called after engine tokenization. A refused command is still
    // acknowledged by the reliable channel, so there is no retry storm.
    template<class Args>
    bool allow(int now, int serverId, unsigned slots, bool localSound,
               bool pure, bool active, bool oldServer, int argc, Args arg) noexcept {
        if (argc < 1) return false;
        const Text verb = arg(0);
        if (verb == "disconnect") return argc == 1;
        if (oldServer) return false;
        if (verb == "userinfo") return argc == 2 && profile.take(now);
        if (verb == "cp") return pure && argc >= 2 && checksums.take(now);
        if (verb == "vdr") return pure && argc == 1 && checksums.take(now);
        if (verb == "muteplayer" || verb == "unmuteplayer")
            return argc == 2 && slots > 0 && slots <= 32 &&
                   number(arg(1), slots - 1) >= 0 && voice.take(now);
        if (!active) return false;
        if (verb == "mr")
            return argc == 4 && serverId > 0 && number(arg(1), 255) == serverId &&
                   number(arg(2), 31) >= 0 && clean(arg(3), 256) && menu.take(now);
        if (verb == "say" || verb == "say_team") {
            if (argc < 2 || argc > 128) return false;
            std::size_t length = 0;
            for (int i = 1; i < argc; ++i) {
                const Text word = arg(i);
                length += word.size() + (i > 1);
                if (length > 256 || !clean(word, 256)) return false;
            }
            return chat.take(now);
        }
        if (verb == "follownext" || verb == "followprev")
            return argc == 1 && observe.take(now);
        if (verb == "kill") return argc == 1 && respawn.take(now);
        // Only the local Zombies host supplies the engine's playback duration.
        if (verb == "sl")
            return localSound && argc == 3 && number(arg(1), 1023) >= 0 &&
                   number(arg(2), 3600000) >= 0;
        // No developer, vote/admin, frontend or legacy file transfer verbs
        // are part of a NEXO match. Add new actions explicitly.
        return false;
    }
};

// No changes to client_t, demo data, snapshots or saves. Each admission
// resets its slot independently of other clients or round restarts.
inline std::array<Player, 32> players{};

inline bool validCount(int count) noexcept { return count >= 1 && count <= 32; }
inline bool inWindow(int stamp, int now) noexcept {
    const auto age = std::int64_t(now) - stamp;
    return stamp >= 0 && age >= -200 && age <= 1000;
}
inline bool canAdvance(int stamp, int last, int now) noexcept {
    return stamp > last && inWindow(stamp, now);
}

// Remove old retransmissions and duplicated samples only after the entire
// delta chain has been decoded. Never change the base of a subsequent delta.
template<class Cmd>
int compact(Cmd *commands, int count, int last, int now) noexcept {
    if (!validCount(count)) return 0;
    int accepted = 0;
    for (int i = 0; i < count; ++i) {
        if (!canAdvance(commands[i].serverTime, last, now)) continue;
        last = commands[i].serverTime;
        commands[accepted++] = commands[i];
    }
    // A loading client (-1, before its first snapshot) can still have clock
    // zero on a long-running map. Enter with a neutral host baseline. Waiting
    // for a synchronized move here would also block the first snapshot.
    if (!accepted && last == -1) {
        commands[0] = Cmd{};
        commands[0].serverTime = now;
        return 1;
    }
    return accepted;
}

template<class Cmd>
void normalize(Cmd &cmd) noexcept {
    // 51 buttons, MSB first, in two 32-bit words.
    cmd.button_bits.array[1] &= ~0x1fff;
    for (auto *axis : { &cmd.forwardmove, &cmd.rightmove, &cmd.pitchmove, &cmd.yawmove })
        if (static_cast<unsigned char>(*axis) == 128) *axis = static_cast<char>(-127);
    if (!cmd.button_bits.testBit(2)) cmd.meleeChargeDist = 0;
}

inline unsigned char charge(unsigned char proposed, float maximum) noexcept {
    if (!(maximum > 0)) return 0;
    return maximum >= proposed ? proposed : static_cast<unsigned char>(maximum);
}

// The prediction is a hint for snapshot compression only. Check the IEEE
// magnitude as bits, including NaN/Inf under builds that use /fp:fast.
inline bool boundedCoordinate(std::uint32_t word) noexcept {
    return (word & 0x7fffffffu) <= 0x49800000u; // +/- 2^20 world units
}
struct Prediction {
    float origin[3]{};
    int time = 0;
    int anim = -1;

    template<class Reader>
    bool read(Reader &r, bool zombies) noexcept {
        static_assert(sizeof(float) == sizeof(std::uint32_t));
        for (float &axis : origin) {
            const auto bits = std::uint32_t(r.word());
            if (!boundedCoordinate(bits)) return false;
            std::memcpy(&axis, &bits, sizeof(axis));
        }
        time = r.word();
        // Consume the optional pose, but keep physics on the authoritative
        // host. Driver input still goes through the ordinary usercmd path.
        if (r.bit()) for (int i = 0; i < 12; ++i) r.word();
        if (zombies) anim = r.word();
        return r.valid();
    }
};
} // namespace BO1Match::FairPlay
