// All synthetic. No socket, endpoint or driver is opened.
#include "../src/backends/objects.h"
#include <cassert>
#include <cstdio>
#include <memory>

using namespace spatial24;
using namespace spatial24::adm_detail;

static void voice(Packet &p,unsigned i,std::uint32_t id,float value,float azimuth,Bus bus=WORLD_3D){
    Meta m{};
    m.id=id;m.channels=1;m.bus=bus;m.gain[0]=1;m.front[0]=.75f;m.front[2]=.25f;
    m.aed={azimuth,0.f,10.f};m.maxDist=20;
    p.voice[i]=m;
    std::fill_n(p.pcm[i][0],p.frames,value);
}

static void mix(){
    auto p=std::make_unique<Packet>();
    p->frames=64;p->count=4;
    voice(*p,0,14,.4f,90.f);
    voice(*p,1,22,.2f,-90.f);
    voice(*p,2,31,.05f,0,DIALOGUE_CENTER);
    voice(*p,3,5,.04f,0,MUSIC_2D);
    Mixer mixer;
    float out[9*64]{};
    mixer.render(*p,out,9);
    mixer.render(*p,out,9);
    assert(mixer.frame.count==1 && mixer.frame.data[0].azimuth==90.f);
    assert(mixer.frame.xyz[0]==-10.f && mixer.frame.data[0].distance==.5f);
    assert(out[8]==.4f && out[2]==.05f && out[7]==.2f);
    assert(out[0]==.03f && out[1]==.01f);
    // Reorder voices and briefly raise a challenger. Keep the current slot.
    voice(*p,0,22,.44f,-90.f);
    voice(*p,1,14,.4f,90.f);
    mixer.render(*p,out,9);
    assert(out[8]==.4f && mixer.frame.data[0].azimuth==90.f);
    voice(*p,0,22,.8f,-90.f);
    mixer.render(*p,out,9);
    assert(out[8+9*63]==0 && out[6+9*63]==.4f);
    mixer.render(*p,out,9);
    assert(out[8+9*63]==.8f && mixer.frame.xyz[0]==10.f);
    assert(out[6]==.4f && mixer.frame.data[0].azimuth==-90.f);
    p->count=0;
    mixer.render(*p,out,9);
    assert(!mixer.frame.count);
    for(auto v:out)assert(!v);
    p->count=MaxVoices;
    for(unsigned i=0;i<p->count;++i)voice(*p,i,i,.5f,0);
    float many[128*64]{};
    mixer.render(*p,many,128);
    assert(mixer.frame.count==120);
    assert(many[63*128+127]==.5f && many[63*128+2]==68.f);
}

static void osc(){
    Bundle b;
    b.begin();
    assert(b.add(1,{true,90.f,-30.f,.5f}));
    assert(b.size==112);
    assert(!std::memcmp(b.wire+60,"/adm/obj/1/w",13));
    assert(!std::memcmp(b.wire+88,"/adm/obj/1/gain",16));
    assert(b.wire[108]==0x3f && b.wire[109]==0x80);
    assert(!std::memcmp(b.wire,"#bundle",8) && b.wire[15]==1 && b.wire[19]==36);
    assert(!std::memcmp(b.wire+20,"/adm/obj/1/aed",15));
    assert(!std::memcmp(b.wire+36,",fff",5));
    const BYTE data[]={0x42,0xb4,0,0,0xc1,0xf0,0,0,0x3f,0,0,0};
    assert(!std::memcmp(b.wire+44,data,12));
    unsigned bundles=1;
    for(unsigned i=2;i<=120;++i){
        if(!b.add(i,{})){b.begin();++bundles;assert(b.add(i,{}));}
        assert(b.size<=1200 && b.size%4==0);
    }
    assert(bundles>1);
    sockaddr_storage a{};int n{};
    assert(parse(L"127.0.0.1:9000",a,n));
    assert(parse(L"[::1]:9000",a,n));
    for(auto *address:{L"localhost:9900",L"255.255.255.255:20",L"224.1.1.1:9",L"127.0.0.1:0",
                       L"0.0.0.0:8080",L"[::]:2222",L"[::1]:65536",L"host",L"1.2.3.4:-1"})
        assert(!parse(address,a,n));
}

int main(){
    mix();osc();
    Objects objects;
    assert(!objects.healthy() && !objects.channels() && !objects.push(nullptr,0));
    puts("PASS priority, hysteresis, stable slots, overflow bed, 120 objects, OSC wire bytes and numeric addresses");
}
