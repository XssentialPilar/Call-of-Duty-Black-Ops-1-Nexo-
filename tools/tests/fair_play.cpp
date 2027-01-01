// Offline unit cases. No game process, remote traffic or external libraries.
#include "../../engine/overlay/src/server_mp/bo1_fair_play.h"
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <limits>
#include <string>
#include <vector>

using namespace BO1Match::FairPlay;
static unsigned checks;
#define CHECK(x) do { ++checks; if (!(x)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #x); std::abort(); } } while (false)

struct Command {
    Command(int stamp = 0) : serverTime(stamp) {}
    int serverTime{};
    struct {
        int array[2]{};
        bool testBit(unsigned n) const { return (unsigned(array[n >> 5]) & (0x80000000u >> (n & 31u))) != 0; }
    } button_bits;
    char forwardmove{}, rightmove{}, pitchmove{}, yawmove{};
    unsigned char meleeChargeDist{};
};

struct Reader {
    std::vector<int> data;
    std::size_t pos{};
    int word() { return pos < data.size() ? data[pos++] : (++pos, -1); }
    int bit() { return word(); }
    bool valid() const { return pos <= data.size(); }
};

static void verbs() {
    Player p;
    bool localAudio = false, pure = false, active = true, stale = false;
    unsigned seats = 18;
    auto accepts = [&](std::initializer_list<Text> args) {
        return p.allow(1000, 32, seats, localAudio, pure, active, stale, int(args.size()),
                       [&](int i) { CHECK(i >= 0 && unsigned(i) < args.size()); return args.begin()[i]; });
    };
    CHECK(accepts({"mr", "32", "0", "allies"}));
    CHECK(accepts({"mr", "32", "31", "changeclass_custom"}));
    CHECK(!accepts({"mr", "32", "32", "allies"}));
    CHECK(!accepts({"mr", "32", "-1", "allies"}));
    CHECK(!accepts({"mr", "32", "0", ""}));
    CHECK(!accepts({"mr", "16", "0", "allies"}));
    CHECK(!accepts({"mr", "32", "4", "abc\n"}));
    CHECK(!accepts({"mr", "32", "4", std::string(257, 'a')}));
    CHECK(!accepts({"mr", "32", "4"}));
    CHECK(accepts({"muteplayer", "17"}));
    CHECK(!accepts({"muteplayer", "18"}));
    CHECK(!accepts({"muteplayer", "32"}));
    seats = 4;
    CHECK(accepts({"unmuteplayer", "3"}));
    CHECK(!accepts({"unmuteplayer", "4"}));
    CHECK(!accepts({"sl", "101", "1250"}));
    localAudio = true;
    CHECK(accepts({"sl", "101", "1250"}));
    CHECK(!accepts({"sl", "1024", "0"}));
    CHECK(!accepts({"sl", "0", "-2"}));
    CHECK(!accepts({"sl", "0", "1.0"}));
    CHECK(accepts({"say_team", "hello", "team"}));
    CHECK(accepts({"say", "hello world"}));
    CHECK(!accepts({"say", std::string(257, 'b')}));
    CHECK(!accepts({"say"}));
    CHECK(accepts({"followprev"}));
    CHECK(accepts({"follownext"}));
    CHECK(accepts({"kill"}));
    CHECK(!accepts({"kill", "4"}));
    CHECK(!accepts({}));
    for (auto verb : {"god","give","take","noclip","ufo","setviewpos","demigod","notarget","ai",
                      "printentities","entitycount","visionsetnight","visionsetnaked","vote","callvote",
                      "download","wwwdl","mlvl","dec20","unknown"})
        CHECK(!accepts({verb}));
    active = false;
    CHECK(!accepts({"kill"}));
    CHECK(!accepts({"say", "test"}));
    CHECK(!accepts({"cp", "1"}));
    CHECK(!accepts({"vdr"}));
    pure = true;
    CHECK(accepts({"cp", "1"}));
    CHECK(accepts({"vdr"}));
    CHECK(accepts({"userinfo", "profile"}));
    stale = true;
    CHECK(!accepts({"userinfo", "profile"}));
    CHECK(accepts({"disconnect"}));
    CHECK(!accepts({"disconnect", "5"}));
}

static void budgets() {
    for (int i = 0; i < 5; ++i) CHECK(players[1].chat.take(200));
    CHECK(!players[1].chat.take(200));
    CHECK(players[2].chat.take(200));
    CHECK(players[1].menu.take(200));
    CHECK(!players[1].chat.take(699));
    CHECK(players[1].chat.take(700));
    CHECK(!players[1].chat.take(701));
    players[1] = {};
    CHECK(players[1].chat.take(701));
    // 60 simulation updates, each receiving eight moves in the same frame.
    for (int frame = 0; frame < 60; ++frame)
        for (int i = 0; i < 8; ++i) CHECK(players[3].think.take(frame * 1000 / 60));
    for (int i = 0; i < 96; ++i) CHECK(players[4].think.take(500));
    CHECK(!players[4].think.take(500));
    CHECK(players[4].think.take(502));
    CHECK(!players[4].think.take(502));
    CHECK(players[4].think.take(1)); // new map
    CHECK(players[4].think.take(INT_MAX));
}

static void controls() {
    CHECK(!validCount(-1) && !validCount(0) && validCount(1) && validCount(32) && !validCount(33));
    CHECK(inWindow(0, 1000) && !inWindow(0, 1001));
    CHECK(inWindow(1200, 1000) && !inWindow(1201, 1000));
    CHECK(!inWindow(INT_MIN, 1000) && !inWindow(INT_MAX, 1000));
    CHECK(!canAdvance(1000,1000,1000) && canAdvance(1001,1000,1000));
    Command cmds[] = {{1},{1500},{1600},{1600},{1501},{INT_MAX},{2020}};
    CHECK(compact(cmds, 7, 1500, 2000) == 2);
    CHECK(cmds[0].serverTime == 1600 && cmds[1].serverTime == 2020);
    CHECK(compact(cmds, 2, 2020, 2040) == 0);
    CHECK(compact(cmds, 33, -1, 2040) == 0);
    Command joining[1]{};
    joining[0].forwardmove = 127;
    joining[0].button_bits.array[0] = -1;
    CHECK(compact(joining, 1, -1, 150000) == 1);
    CHECK(joining[0].serverTime == 150000 && !joining[0].forwardmove && !joining[0].button_bits.array[0]);
    CHECK(compact(joining, 1, 150000, 150001) == 0);
    Command cmd{};
    cmd.forwardmove = char(-128);
    cmd.rightmove = 127;
    cmd.button_bits.array[1] = -1;
    cmd.meleeChargeDist = 127;
    normalize(cmd);
    CHECK(int(cmd.forwardmove) == -127 && cmd.rightmove == 127);
    CHECK(unsigned(cmd.button_bits.array[1]) == 0xffffe000u);
    CHECK(cmd.meleeChargeDist == 0);
    cmd.button_bits.array[0] |= 1 << 29;
    cmd.meleeChargeDist = 64;
    normalize(cmd);
    CHECK(cmd.meleeChargeDist == 64);
    CHECK(charge(64, 128.0f) == 64);
    CHECK(charge(220, 128.0f) == 128);
    CHECK(charge(225, 200.0f) == 200);
    CHECK(charge(225, 0.0f) == 0);
    CHECK(charge(225, std::numeric_limits<float>::quiet_NaN()) == 0);
}

static void prediction() {
    CHECK(boundedCoordinate(0x49800000u));
    CHECK(boundedCoordinate(0xc9800000u));
    CHECK(!boundedCoordinate(0x49800001u));
    CHECK(!boundedCoordinate(0x7fc00000u));
    CHECK(!boundedCoordinate(0xff800000u));
    for (bool zombies : {false, true}) for (bool vehicle : {false, true}) {
        Reader r{{0, 0x3f800000, 0, 2500, int(vehicle)}};
        if (vehicle) r.data.insert(r.data.end(), 12, 0);
        if (zombies) r.data.push_back(2222);
        Prediction p;
        CHECK(p.read(r, zombies));
        CHECK(r.pos == r.data.size());
        CHECK(p.origin[1] == 1.0f && p.time == 2500 && p.anim == (zombies ? 2222 : -1));
        r.pos = 0;
        r.data.pop_back();
        CHECK(!p.read(r, zombies));
    }
}

int main() {
    verbs();
    budgets();
    controls();
    prediction();
    std::printf("PASS NEXO host fair play, %u checks\n", checks);
}
