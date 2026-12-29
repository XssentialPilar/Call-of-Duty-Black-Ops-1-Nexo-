// Build with cl /std:c++17 /EHsc /Iengine/overlay/src tools/tests/playercard_store.cpp
// Run in a new temporary working directory. No game files or existing profiles.
#include <ui/bo1_card_store.h>
#include <cassert>
#include <string>
#include <fstream>

using namespace NexoLan::Cards;
using BO1CardStore::File;
using BO1CardStore::Result;
static Wire makeCard(int index){
    Wire w{};
    w[0]=1;w[1]=2;
    write16(w,2,index+1);
    std::memcpy(w.data()+4,index?"TWO":"ONE",3);
    for(int layer=0;layer<12;++layer){
        int o=16+layer*28;
        write16(w,o,(layer+index)%2);
        write16(w,o+2,layer+1);
        putFloat(w,o+4,layer*.02f);
        putFloat(w,o+8,-.125f);
        putFloat(w,o+12,-.25f);
        putFloat(w,o+16,0.f);
        putFloat(w,o+20,15.f);
        w[o+24]=layer%2;
        w[o+25]=index%2;
    }
    return w;
}
int main(){
    if(!CreateDirectoryA("card-tests",nullptr))return 2;
    File files[8];
    for(unsigned i=0;i<8;i++){
        auto &f=files[i];
        assert(f.setup("card-tests",i));
        assert(f.load()==Result::missing && f.commit(makeCard(i)));
        File again;
        assert(again.setup("card-tests",i) && again.load()==Result::valid && again.base.bytes==makeCard(i));
        assert(GetFileAttributesA(f.path[1])!=INVALID_FILE_ATTRIBUTES);
    }
    auto &f=files[0];
    File older=f;
    Wire card=makeCard(0);
    for(int index:{0,4,9,17,19,23,39,40,42,351}){
        auto bad=card;bad[index]=255;
        assert(!valid(bad) && !f.commit(bad));
    }
    auto nan=card;
    write16(nan,22,0x7fc0);
    assert(!valid(nan));
    card[1]=5;
    assert(f.commit(card));
    assert(!older.commit(makeCard(4)));
    std::ofstream(f.path[0],std::ios::binary)<<"invalid";
    assert(f.load()==Result::valid && f.active==1 && f.base.bytes==card);
    std::ofstream(f.path[1],std::ios::binary)<<"bad";
    assert(f.load()==Result::damaged && !f.commit(card));
    BO1CardStore::Record other{};
    assert(files[3].read(files[1].path[0],other)==Result::damaged);
    auto conflicting=files[2].base;
    conflicting.bytes=makeCard(4);
    assert(!files[2].replace(-1,conflicting) && !files[2].replace(2,conflicting));
    assert(files[2].replace(0,conflicting));
    assert(files[2].load()==Result::damaged && !files[2].commit(makeCard(5)));
    puts("PASS all eight profiles, 12 layers, stale writer, fallback, corrupt copies, profile binding, wire limits");
}
