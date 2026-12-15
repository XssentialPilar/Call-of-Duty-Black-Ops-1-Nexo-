#ifdef NDEBUG
#error Enable assertions when running this test.
#endif
#include <cassert>
#include <initializer_list>
#include "../../engine/overlay/src/client/bo1_zm_end.h"
int main() {
    bo1zm::Match room;
    for(int round=0;round<10000;++round) {
        assert(!room.active());
        room.notice(nullptr);
        room.notice("player_downed");
        room.notice("end_game_extra");
        room.notice("round_end");
        room.notice("revived");
        for(int mode:{0,4,5,6,7})
            assert(!bo1zm::gameOver(room.active(),mode));
        room.notice("end_game");
        room.notice("end_game");
        room.notice("round_end");
        for(int mode:{0,4,6,7})
            assert(bo1zm::gameOver(room.active(),mode));
        assert(!bo1zm::gameOver(room.active(),5));
        room.reset();
        assert(!bo1zm::gameOver(room.active(),0));
    }
}
