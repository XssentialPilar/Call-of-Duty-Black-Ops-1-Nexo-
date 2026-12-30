#define NOMINMAX
#include <Windows.h>
#include <algorithm>
#include <atomic>
#include <array>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <random>
#include <thread>
#include <vector>
// Force the post-publication reread to fail without changing the production
// writer. The handle is accessed only before dispatch and after joining.
static bool blockPublished=false;
static HANDLE held=INVALID_HANDLE_VALUE;
static BOOL WINAPI publishForTest(LPCSTR src,LPCSTR dst,DWORD flags){
    const BOOL ok=MoveFileExA(src,dst,flags);
    if(ok && blockPublished){
        held=CreateFileA(dst,GENERIC_READ,0,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        assert(held!=INVALID_HANDLE_VALUE);
    }
    return ok;
}
#define MoveFileExA publishForTest
#include "ui/bo1_profile_checkpoint.h"
#undef MoveFileExA
#include "live/bo1_stat_delta.h"

template<size_t Bytes> struct FullScan {
    struct Bank{unsigned char mask[Bytes]{},value[Bytes]{};} banks[2];
    std::mutex lock;
    std::atomic<bool> dirty{false};
    void push(bool global,size_t start,unsigned bits,const unsigned char* src){
        std::lock_guard<std::mutex> hold(lock);
        auto &b=banks[global];
        for(size_t i=start;i<start+bits;++i){
            unsigned char m=static_cast<unsigned char>(1u<<(i%8));
            b.mask[i/8]|=m;
            b.value[i/8]=(b.value[i/8]&~m)|(src[i/8]&m);
        }
        dirty=true;
    }
    bool apply(unsigned char *left,unsigned char *right){
        std::lock_guard<std::mutex> hold(lock);
        if(!dirty)return false;
        for(int j=0;j<2;++j){
            auto *dst=j?right:left;
            auto &b=banks[j];
            for(size_t k=0;k<Bytes;++k)if(b.mask[k]){
                dst[k]=(dst[k]&~b.mask[k]) | (b.value[k]&b.mask[k]);
                b.mask[k]=0;
            }
        }
        dirty=false;return true;
    }
};

template<size_t Bytes> void compare(){
    static LocalStats::Journal<Bytes> journal;
    static FullScan<Bytes> scalar;
    using Block=std::array<unsigned char,Bytes>;
    static Block in{},a{},b{},wantA{},wantB{};
    std::mt19937 rng(7);
    assert(!journal.push(false,0,0,in.data()));
    assert(!journal.push(false,0,33,in.data()));
    assert(!journal.pushBoth(Bytes*8,1,in.data()));
    assert(!journal.pushBoth(Bytes*8-1,2,in.data()));
    assert(!journal.pushBoth(size_t(-1),1,in.data()));
    assert(!journal.pushBoth(0,1,nullptr));
    assert(!journal.pending());
    auto stage=[&](size_t at,unsigned bits){
        const bool mode=rng()&1;
        in[at/8]=static_cast<unsigned char>(rng());
        if(rng()%3==0){
            assert(journal.pushBoth(at,bits,in.data()));
            for(int j=0;j<2;++j)scalar.push(j!=0,at,bits,in.data());
        }else{
            assert(journal.push(mode,at,bits,in.data()));
            scalar.push(mode,at,bits,in.data());
        }
    };
    auto verify=[&]{
        assert(journal.pending() && !journal.apply(nullptr,b.data()) && journal.pending());
        assert(scalar.apply(wantA.data(),wantB.data()));
        assert(journal.apply(a.data(),b.data()));
        assert(a==wantA && b==wantB);
        assert(!journal.pending() && !journal.apply(a.data(),b.data()));
    };
    for(size_t i=0;i<Bytes;++i)stage(8*i,8);
    verify();
    for(unsigned k=0;k<400;++k){
        for(unsigned n=0;n<90;++n){
            const unsigned bits=1+(rng()%32);
            size_t at=rng()%(Bytes*8-bits+1);
            if(n==0)at=Bytes*8-bits;
            if(n==1 && Bytes>40)at=255;
            stage(at,bits);
        }
        verify();
    }
}
void mirror(){
    LocalStats::Journal<64> j;
    std::array<unsigned char,64> normal{},global{};
    std::atomic<bool> done=false;
    std::thread producer([&]{
        std::array<unsigned char,64> input{};
        for(unsigned x=1;x<=100000;++x){
            memcpy(input.data()+40,&x,sizeof x);
            assert(j.pushBoth(320,32,input.data()));
        }
        done=true;
    });
    do {
        if(j.apply(normal.data(),global.data()))assert(normal==global);
    }while(!done || j.pending());
    producer.join();
    unsigned last=0;
    memcpy(&last,normal.data()+40,4);
    assert(last==100000);
}
using Clock=std::chrono::steady_clock;
static double us(Clock::time_point start){return std::chrono::duration<double,std::micro>(Clock::now()-start).count();}
template<class J> double batch(J &j){
    static unsigned char in[40960]{},a[40960]{},b[40960]{};
    std::vector<double> samples;
    for(int s=0;s<9;++s){
        auto start=Clock::now();
        for(unsigned i=0;i<128;++i){
            in[40]=(unsigned char)i;
            j.push(false,320,17,in);
            j.push(true,320,17,in);
            j.push(false,327655,23,in);
            assert(j.apply(a,b));
        }
        assert(a[40]==127 && b[40]==127);
        samples.push_back(us(start)/128.0);
    }
    std::sort(samples.begin(),samples.end());return samples[4];
}
void snapshots(unsigned mode){
    using namespace bo1pad::store;
    Book book;
    Checkpoint queue;
    using R=Checkpoint::Result;
    bool dirty=true;
    assert(book.load(".",mode));
    assert(!book.data.gen && queue.collect(book,dirty,false)==R::Idle);
    for(int i=0;i<4;++i)book.data.user[i].kills=10+i;
    assert(queue.submit(book));
    assert(!queue.submit(book));
    for(int i=0;i<4;++i)book.data.user[i].kills+=4;
    assert(queue.collect(book,dirty,true)==R::Saved && dirty);
    Book disk;
    assert(disk.load(".",mode));
    for(int i=0;i<4;++i){
        assert(disk.data.user[i].kills==10+i);
        assert(book.data.user[i].kills==14+i);
    }
    disk.data.user[2].kills+=2;
    assert(disk.commit(disk.data));
    assert(queue.submit(book));
    assert(queue.collect(book,dirty,true)==R::Saved && !dirty);
    assert(disk.load(".",mode) && disk.data.user[2].kills==18);
    HANDLE lock=CreateFileA(book.lockPath,GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    assert(lock!=INVALID_HANDLE_VALUE);
    dirty=true;
    book.data.user[1].assists++;
    assert(queue.submit(book));
    assert(queue.collect(book,dirty,true)==R::Failed && dirty);
    CloseHandle(lock);
    assert(queue.submit(book));
    assert(queue.collect(book,dirty,true)==R::Saved && !dirty);
    assert(disk.load(".",mode) && disk.data.user[1].assists==1);
    // A transient sharing violation occurs AFTER the verified replacement.
    // Keep a later sample and retry without double crediting the first one.
    book.data.user[0].assists=3;
    dirty=blockPublished=true;
    assert(queue.submit(book));
    book.data.user[0].assists=5;
    assert(queue.collect(book,dirty,true)==R::Failed && dirty);
    assert(book.data.user[0].assists==5 && book.baseline.user[0].assists==3);
    blockPublished=false;assert(CloseHandle(held));
    assert(disk.load(".",mode) && disk.data.user[0].assists==3);
    disk.data.user[0].assists+=2;
    assert(disk.commit(disk.data));
    assert(queue.submit(book));
    assert(queue.collect(book,dirty,true)==R::Saved && !dirty);
    assert(disk.load(".",mode) && disk.data.user[0].assists==7);
    blockPublished=true;
    book.data.user[0].deaths+=6;
    assert(!book.commit(book.data));
    blockPublished=false;assert(CloseHandle(held));
    assert(book.commit(book.data));
    assert(disk.load(".",mode) && disk.data.user[0].deaths==6);
    std::vector<double> sync,asyncStart,total;
    for(int i=0;i<13;++i){
        book.data.user[0].sessions++;
        auto start=Clock::now();
        assert(book.commit(book.data));
        sync.push_back(us(start));
        book.data.user[0].sessions++;
        start=Clock::now();
        assert(queue.submit(book));
        asyncStart.push_back(us(start));
        auto r=queue.collect(book,dirty,false);
        if(r==R::Pending)r=queue.collect(book,dirty,true);
        assert(r==R::Saved && !dirty);
        total.push_back(us(start));
    }
    assert(disk.load(".",mode) && disk.data.user[0].sessions==26 && disk.data.user[2].kills==18);
    for(auto *v:{&sync,&asyncStart,&total})std::sort(v->begin(),v->end());
    printf("%s local median us: blocking commit %.2f, dispatch %.2f, end-to-end %.2f\n",
        mode?"MP":"ZM",sync[6],asyncStart[6],total[6]);
}
int main(){
    static_assert(sizeof(void*)==4);
    compare<4>();compare<35>();compare<40960>();mirror();
    static FullScan<40960> oldJournal;
    static LocalStats::Journal<40960> newJournal;
    const auto a=batch(oldJournal),b=batch(newJournal);
    printf("PASS 108000 mixed fields, partial groups, 100000 concurrent mirrored writes\n");
    printf("x86 sparse work median us: %.3f -> %.3f\n",a,b);
    snapshots(0);snapshots(1);
    puts("PASS two modes, four players, overlapping deltas, no second writer, external saves, lock recovery, sync/async recheck failure, no duplicate credit and reload");
}
