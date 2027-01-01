#include "bo1_host_pacing.h"
#include <cassert>
#include <cstdio>

int main(){
    using namespace NexoLan::Pacing;
    Host host;
    Queue q;
    unsigned char wire[mtu]{};
    unsigned sent=0;
    auto send=[&](const unsigned char *data,unsigned size){
        assert(size==mtu && data[0]==sent);
        ++sent;
        return true;
    };
    constexpr uint32_t start=0xfffffffeu;
    assert(!q.push(start,wire,mtu+1));
    for(unsigned i=0;i<32;++i){
        wire[0]=static_cast<unsigned char>(i);
        assert(q.push(start,wire,sizeof wire));
    }
    assert(!q.fits(1) && !q.push(start,wire,1));
    assert(q.drain(host,start,send) && sent==6);
    assert(q.drain(host,0,send) && sent==7);
    assert(q.drain(host,1,send) && sent==7);
    assert(q.drain(host,2,send) && sent==8);
    assert(q.drain(host,64,send) && sent==8 && q.empty());

    Queue peers[10];
    Host shared;
    sent=0;
    for(auto &peer:peers){
        for(int i=0;i<6;++i)assert(peer.push(10,wire,sizeof wire));
        assert(peer.drain(shared,10,[&](const unsigned char*,unsigned){++sent;return true;}));
    }
    assert(sent==32);
    for(auto &peer:peers)assert(peer.drain(shared,11,[&](const unsigned char*,unsigned){++sent;return true;}));
    assert(sent==38);
    assert(!peers[9].drain(shared,12,[](const unsigned char*,unsigned){return false;}) && peers[9].empty());
    std::puts("PASS bounded UDP pacing, fairness budgets, FIFO, expiry, send failure and timer wrap");
}
