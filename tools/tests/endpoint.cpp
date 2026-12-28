// Standalone. Windows also checks the monitor with synthetic samples. No
// endpoint, audio engine, COM object or Windows session is created.
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include "../../engine/overlay/src/sound/bo1_endpoint.h"

#if defined(_WIN32)
#include <atomic>
#include <string>
#include <mutex>
#include <utility>
#include <process.h>
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <endpointvolume.h>
#include <xaudio2.h>
#define SND_MAX_VOICES 2
namespace PlayerAudio {
template<class T> void drop(T*&p) {if(p){p->Release();p=nullptr;}}
static std::wstring deviceId(IMMDevice*) {return{};}
static bool testing(){return false;}
}
static void BO1_Trace(const char*){}
#include "../../engine/overlay/src/sound/bo1_endpoint.inl"
static void observations(){
    using namespace NexoEndpoint;
    Monitor m;
    assert(!m.pending());
    m.armed=true;
    m.published={L"USB", {6, 48000, 0x3f, 0xfffe, 32, 32, 3}, 74, 0};
    m.dirty=true;
    assert(m.pending());
    m.consume();
    assert(!m.pending() && m.target.mix.available() && m.target.volume==74);
    m.retry.fail(0);
    m.published.id=L"usb";
    m.published.volume=0;m.published.muted=1;
    m.dirty=true;m.consume();
    assert(m.retry.failures==1 && m.target.muted==1 && m.target.volume==0);
    m.published.id=L"HEADSET";
    m.dirty=true;m.consume();
    assert(m.retry.failures==0);
    m.retry.fail(42);
    m.published.mix.rate=44100;m.dirty=true;m.consume();
    assert(m.retry.failures==0 && m.target.mix.rate==44100);
    m.published={};m.dirty=true;m.consume();
    assert(!m.target.mix.available());
    m.OnCriticalError(XAUDIO2_E_DEVICE_INVALIDATED);
    assert(m.pending() && m.critical.load());
    m.stop();
    assert(!m.pending() && !m.critical.load() && !m.armed);
}
#endif
int main(){
    using namespace NexoEndpoint;
    Format a{6, 48000, 0x3f, 0xfffe, 32, 32, 3};
    assert(a.available() && !Format{}.available());
    for(auto member:{&Format::channels,&Format::rate,&Format::mask,&Format::tag,
                     &Format::bits,&Format::validBits,&Format::encoding}){
        auto b=a;
        assert(a==b);
        ++(b.*member);
        assert(!(a==b));
    }
    Retry r;
    std::uint32_t tick=0xfffffff0u;
    assert(r.due(tick));
    for(auto wait:{250u,500u,1000u,2000u,4000u,4000u}){
        r.fail(tick);
        assert(!r.due(tick));
        tick+=wait;
        assert(!r.due(tick-1) && r.due(tick));
    }
    r.reset();assert(!r.failures && r.due(10));
    assert(offset(22051,44100,false,1)==22051);
    assert(offset(1023,2048,false,512)==512);
    assert(offset(2048,2048,false,512)==2048);
    assert(offset(2048,2048,true,512)==0);
    assert(offset(0x100000000ull+1027,2048,true,512)==1024);
    assert(offset(0x100000000ull+1027,2048,false,512)==2048);
    assert(!offset(10,0,true,1) && !offset(10,32,true,0));
#if defined(_WIN32)
    observations();
#endif
    std::puts("Windows endpoint policy and stream offsets OK");
}
