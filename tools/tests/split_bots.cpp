#ifdef NDEBUG
#error Run with assertions enabled
#endif
#include "../../engine/overlay/src/client/bo1_split_bots.h"
#include <cassert>
#include <cstdio>

int main()
{
    using namespace SplitBots;
    auto coop = resolve(true,2,18,0,4,17,true);
    assert(coop.joinHost && coop.count()==4 && coop.enemy==4);
    auto manual = resolve(true,2,18,1,4,17,false);
    assert(!manual.joinHost && manual.count()==5 && manual.total==0);
    assert(!resolve(true,4,18,1,0,0,true).joinHost);
    assert(!resolve(true,2,18,0,0,17,true).count());
    assert(!resolve(false,2,18,1,4,0,true).count());
    assert(!resolve(false,5,18,1,4,17,true).count());
    assert(!resolve(true,1,18,1,4,17,true).count());
    int checked=0;
    for(int seats=2;seats<=4;++seats) {
        assert(limits(seats,24).total==18-seats);
        assert(limits(seats,18).friendly==9-seats);
        for(int capacity=0;capacity<=32;++capacity)
            for(int a=-1;a<=18;++a) for(int b=-1;b<=18;++b) {
                auto p=resolve(true,seats,capacity,a,b,17,true);
                auto f=resolve(false,seats,capacity,a,b,a+b,true);
                int room=capacity>=seats ? capacity-seats : 0;
                assert(p.count()<=room && p.count()+seats<=18 && !p.total);
                assert(p.friendly>=0 && p.friendly+seats<=9 && p.enemy>=0 && p.enemy<=9);
                assert(p.joinHost==(p.enemy>0));
                assert(f.count()<=room && f.total+seats<=18 && f.total>=0);
                assert(!f.friendly && !f.enemy && !f.joinHost);
                ++checked;
            }
    }
    std::printf("Split MP bot limits, independent counts and team choices OK (%d cases)\n", checked);
}
