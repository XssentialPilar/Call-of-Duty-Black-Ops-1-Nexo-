// Build with MSVC or g++ -std=c++17 ... -lcrypt32. Give an empty temporary root.
#include "../../engine/overlay/src/ui/bo1_profile_store.h"
#include "../../engine/overlay/src/client/bo1_admission.h"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <string>
#ifdef NDEBUG
#error Tests require assertions
#endif
namespace fs=std::filesystem;
using namespace bo1pad::store;
using namespace NexoLan::Ice;
static void admission(){
    const uint64_t start=(1ull<<32)-100;
    Admission lobby{};
    Grant pass{};
    pass.recipient[0]=17;pass.request[0]=43;
    pass.retries[0][0]=1;pass.retries[1][0]=2;
    Grant *g=lobby.reserve(pass);
    assert(g && g->issue(start) && g->issue(start+50000));
    assert(g->deadline==start+60000 && g->current(start+59999));
    assert(!g->redeem(start+60000) && !g->mistake(start+60000,pass.retries[0]));
    assert(!lobby.reserve(pass));
    pass.request[0]++;
    assert(!lobby.reserve(pass));
    pass.recipient[0]++;
    g=lobby.reserve(pass);
    assert(g && g->issue(start) && !g->mistake(start+10,Grant::Id{}));
    assert(g->mistake(start+200,pass.retries[0]));
    assert(g->deadline==start+120200 && !g->mistake(start+300,pass.retries[0]));
    assert(g->current(start+120199) && !g->redeem(start+120200));
    pass.recipient[0]++;pass.request[0]++;
    g=lobby.reserve(pass);
    assert(g && g->issue(start) && g->mistake(start+200,pass.retries[0]));
    assert(g->mistake(start+210,pass.retries[1]) && !g->redeem(start+211));
    pass.request[0]++;
    assert(!lobby.reserve(pass));
    lobby={};
    g=lobby.reserve(pass);
    assert(g && g->issue(start) && g->redeem(start+59999));
    assert(!g->redeem(start+59999) && !g->issue(start+59999) && !lobby.reserve(pass));
    puts("PASS host deadline 60000 / correction 120000 ms, single use, second failure, new lobby");
}
static void profiles(const char *path,unsigned mode){
    Book b;
    assert(b.load(path,mode));
    Snapshot old=b.data;
    old.user[2]={4,150,7,1,3};
    old.gen=77;old.checksum=hash(old);
    std::ofstream(b.legacy[0],std::ios::binary).write(reinterpret_cast<char*>(&old),sizeof old);
    assert(b.load(path,mode) && b.data.user[2].kills==7);
    Book concurrent;
    assert(concurrent.load(path,mode));
    b.data.user[2].kills+=5;
    assert(b.commit(b.data));
    concurrent.data.user[2].kills+=9;
    concurrent.data.user[6].sessions++;
    assert(concurrent.commit(concurrent.data));
    b.data.user[2].kills++;
    assert(b.commit(b.data));
    Book check;
    assert(check.load(path,mode));
    assert(check.data.gen==80 && check.data.user[2].kills==22 && check.data.user[6].sessions==1);
    assert(fs::file_size(check.path[0])>sizeof old && fs::file_size(check.path[1])>sizeof old);
    assert(fs::file_size(check.legacy[0])==sizeof old);
    auto stale=check.data;
    --stale.user[2].kills;
    assert(!check.commit(stale));
    assert(check.baseline.user[2].kills==22);
    Snapshot probe{};
    assert(check.read(-1,probe)==Corrupt && check.read(2,probe)==Corrupt);
    auto slot=check.active;
    std::ofstream(check.path[slot],std::ios::binary).put('x');
    assert(check.load(path,mode) && check.active!=slot && check.data.user[2].kills==21);
    std::ofstream(check.path[check.active],std::ios::binary).put('x');
    assert(!check.load(path,mode) && !check.commit(old));
    puts(mode?"PASS MP saved profiles":"PASS ZM saved profiles");
}
int main(int argc,char **argv){
    assert(argc==2 && fs::create_directory(argv[1]));
    admission();
    profiles(argv[1],0);profiles(argv[1],1);
}
