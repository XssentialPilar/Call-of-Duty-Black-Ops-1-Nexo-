#ifdef NDEBUG
#error Test requires assertions
#endif
#include "../../engine/overlay/src/qcommon/bo1_processors.h"
#include <cassert>
#include <cstdio>
int main(){
    BO1Processors p;
    p.allowed=0x3f;
    p.add(0xc0,2);
    assert(!p.physical);
    p.add(0x03,0);
    p.add(0x0c,2);
    p.add(0x30,2);
    p.add(0x04,1);
    assert(p.physical==3 && p.seen==p.allowed);
    assert(p.cores[0].id==2 && p.cores[1].id==4 && p.cores[2].id==0);
    BO1Processors restricted;
    restricted.allowed=0x12;
    restricted.add(3,0);
    restricted.add(12,0);
    restricted.add(48,0);
    assert(restricted.physical==2 && restricted.cores[0].id==1 && restricted.cores[1].id==4);
    using Entry=BO1Processors::SetInfo;
    Entry records[]={
        {32,0,90,0,0,0,0,0,0,0},{32,0,91,0,1,0,0,0,0,0},
        {32,0,92,0,2,1,0,0,2,0},{32,0,93,0,3,2,0,0,1,2},
        {32,0,94,0,4,3,0,0,2,6}};
    unsigned char raw[5*32]{};
    for(unsigned i=0;i<5;++i)memcpy(raw+i*32,&records[i],sizeof(Entry));
    BO1Processors hybrid;
    hybrid.allowed=31;
    assert(hybrid.readSets(raw,sizeof raw,nullptr,0));
    assert(hybrid.hybrid && hybrid.logical==4 && hybrid.physical==3 && hybrid.cores[0].id==2);
    ULONG ids[]={91,94};
    BO1Processors selected;
    selected.allowed=31;
    assert(selected.readSets(raw,sizeof raw,ids,2));
    assert(selected.allowed==18 && selected.physical==2 && selected.cores[0].id==4);
    BO1Processors bad;
    bad.allowed=31;
    assert(!bad.readSets(raw,sizeof raw-17,nullptr,0));
    raw[12]=1;
    assert(!bad.readSets(raw,sizeof raw,nullptr,0) && bad.automatic);
    auto &actual=BO1Processors::get();
    assert(!actual.physical || actual.physical<=actual.logical);
    std::printf("Windows CPU sets %d hybrid %d auto %d\n",actual.sets,actual.hybrid,actual.automatic);
    std::printf("CPU topology OK, %u physical, %u logical\n",actual.physical,actual.logical);
}