#include "../src/hook_x86/engine.h"
#include <cstdio>
using namespace spatial24;
#define CHECK(c) do{if(!(c)){std::fprintf(stderr,"check failed at %d\n",__LINE__);return 1;}}while(0)
static int __cdecl fakeSink(Bridge *b,const Captured* s,unsigned n,unsigned frames,float gain){
    return b->submit(s,n,frames,gain);
}
int main(){
    const float bed[8]={0,0,0,.03f,0,0,1,0};
    Meta m{};m.channels=1;m.id=8;m.bus=WORLD_3D;
    fromMatrix(m,bed,8);
    CHECK(m.fallback && std::abs(m.aed.az-90)<.01f && m.lfe[0]==bed[3]);
    CHECK(direction(m.aed,0,100,0) && std::abs(m.aed.metres-2.54f)<.001f);
    CHECK(direction(m.aed,0,0,1)&&m.aed.el==90);
    CHECK(!direction(m.aed,NAN,0,0));
    Layout d{};Settings cfg;
    CHECK(preset("7.1.4",d) && engine.field.init(d,cfg));
    engine.channels=d.count;engine.enabled=engine.local=true;
    engine.bass.prepare(engine.field,cfg);
    for(unsigned k=0;k<d.count;++k)engine.pins[k]=k;
    float source[960]{},mix[12*480]{};
    std::fill_n(source,480,.3f);
    m.fallback=0;m.lfe[0]=0;m.aed={45,45,4};
    engine.begin(7,48000,1);
    engine.update(7,m,false);
    engine.source(7,1,480,source);
    engine.sum(false,12,480,mix);
    unsigned speaker=0;
    for(unsigned j=0;j<12;++j)if(mix[j*480]>.1f){speaker=j;break;}
    CHECK(d.speakers[speaker].el>0 && d.speakers[speaker].az<0);
    engine.finish(12,480,mix);
    for(float z:mix)CHECK(std::isfinite(z));
    std::fill_n(mix,12*480,0.f);
    m={};m.channels=2;m.id=9;m.bus=MUSIC_2D;m.front[0]=m.front[3]=1;
    engine.update(7,m,true);
    engine.source(7,2,480,source);
    engine.sum(true,12,480,mix);
    CHECK(mix[0]==.3f);
    for(unsigned i=480;i<12*480;++i)CHECK(mix[i]==0.f);
    engine.stop();
    auto ring=std::make_unique<Ring>();ring->init();ring->online=2;ring->heartbeat=1;
    Bridge bridge;bridge.ring=ring.get();
    engine.client=&bridge;engine.send=fakeSink;engine.enabled=true;engine.channels=2;
    NativeProfile profile{};profile.gain=.625f;bridge.profile.send(profile);
    engine.update(7,m,true);engine.source(7,2,480,source);
    std::fill_n(mix,960,1.f);engine.finish(2,480,mix);
    CHECK(mix[0]>.98f && mix[479]==0.f);
    const auto *packet=ring->read();
    CHECK(packet && packet->count==1 && packet->profile.gain==.625f && packet->direct[0]);
    for(unsigned i=0;i<6;++i){
        while(ring->read())ring->release();
        std::fill_n(mix,960,1.f);engine.finish(2,480,mix);
    }
    CHECK(mix[479]==1.f && mix[959]==1.f);
    engine.client=nullptr;engine.stop();
    std::puts("PASS native world height, horizontal recovery, stereo isolation and stale daemon -> passthrough");
}