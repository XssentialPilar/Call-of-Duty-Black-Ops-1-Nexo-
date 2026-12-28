#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <cstdio>
#include <cwchar>
#include "winobjects.h"
#include "../common/shared_memory_ipc.hpp"

namespace spatial24 {
namespace adm_detail {

constexpr unsigned bed=8,slots=MaxPins-bed;
constexpr float radians=.01745329252f;
struct Position {
    bool used;
    float azimuth,elevation,distance,spread;
};
struct Frame {
    unsigned count{};
    Position data[slots]{};
    float xyz[3*slots]{};
};

inline float sane(float x)noexcept{return std::isfinite(x)?x:0.f;}
inline AED location(AED a)noexcept{
    a.az=(std::clamp)(sane(a.az),-180.f,180.f);
    a.el=(std::clamp)(sane(a.el),-90.f,90.f);
    a.metres=(std::clamp)(sane(a.metres),0.f,100000.f);
    return a;
}
inline void position(Frame &frame,unsigned o,const Meta &m)noexcept{
    const auto a=location(m.aed);
    const float d=a.metres>0?a.metres:1.f;
    const float max=sane(m.maxDist);
    // ADM-OSC 1.0 aed is left-positive and normalized. Microsoft Spatial
    // Sound instead uses metres, X right, Y up, Z towards the listener.
    frame.data[o]={true,a.az,a.el,max>0 && a.metres>0?(std::min)(d/max,1.f):1.f,std::clamp(sane(m.spread),0.f,1.f)};
    const float horizontal=d*std::cos(a.el*radians);
    frame.xyz[3*o]=-horizontal*std::sin(a.az*radians);
    frame.xyz[3*o+1]=d*std::sin(a.el*radians);
    frame.xyz[3*o+2]=-horizontal*std::cos(a.az*radians);
    frame.count=(std::max)(frame.count,o+1);
}

// Equal-power projection onto the adjacent 7.1 speakers for world voices
// that didn't win a hardware object this quantum. LFE remains a separate send.
struct Pair {
    unsigned a,b;
    float x,y;
};
inline Pair pair(float degrees)noexcept{
    constexpr float angle[]={0,30,90,135,225,270,330,360};
    constexpr unsigned pin[]={2,0,6,4,5,7,1,2};
    if(degrees<0)degrees+=360.f;
    unsigned k=0;
    while(k<6 && degrees>angle[k+1])++k;
    const float t=(degrees-angle[k])/(angle[k+1]-angle[k])*1.57079632679f;
    return {pin[k],pin[k+1],std::cos(t),std::sin(t)};
}

struct Mixer {
    struct Slot {bool used;std::uint32_t id;};
    Slot old[slots]{};
    Frame frame{};
    void render(const Packet &p,float *out,unsigned channels)noexcept{
        frame={};
        if(!out || channels<=bed || channels>MaxPins || !p.frames || p.frames>Quantum)return;
        std::fill_n(out,channels*p.frames,0.f);
        if(p.count>MaxVoices)return;
        const unsigned budget=channels-bed;
        float rank[MaxVoices]{};
        int previous[MaxVoices],selected[MaxVoices];
        bool priority[MaxVoices]{},busy[slots]{},fadeOut[MaxVoices]{};
        std::fill_n(previous,MaxVoices,-1);
        std::fill_n(selected,MaxVoices,-1);
        for(unsigned i=0;i<p.count;++i){
            const auto &m=p.voice[i];
            if(m.bus!=WORLD_3D || m.channels<1 || m.channels>2)continue;
            for(unsigned j=0;j<budget;++j)if(old[j].used && old[j].id==m.id){
                previous[i]=int(j);break;
            }
            // Level after native attenuation, proximity, focus and a retention
            // bonus to avoid constantly reassigning near-equal sources.
            float peak=0;
            for(unsigned k=0;k<m.channels;++k){
                const float gain=std::abs(sane(m.gain[k]));
                for(unsigned f=0;f<p.frames;++f)
                    peak=(std::max)(peak,std::abs(sane(p.pcm[i][k][f]))*gain);
            }
            const float spread=(std::clamp)(sane(m.spread),0.f,1.f);
            rank[i]=peak*(1.f-.5f*spread)*(m.fallback?.5f:1.f)*
                    (previous[i]<0?1.f:1.414214f)/(1.f+.015f*location(m.aed).metres);
        }
        unsigned order[slots]{},winners=0;
        for(unsigned j=0;j<budget;++j){
            int best=-1;
            for(unsigned i=0;i<p.count;++i){
                if(priority[i] || rank[i]<=1.e-7f)continue;
                if(best<0 || rank[i]>rank[best] ||
                   (rank[i]==rank[best] && p.voice[i].id<p.voice[best].id))best=int(i);
            }
            if(best<0)break;
            order[winners++]=unsigned(best);
            priority[best]=true;
        }
        // First retain incumbents. A demoted source crossfades to the bed for
        // one block before its slot changes identity. Never drop its samples.
        for(unsigned i=0;i<p.count;++i){
            const int slot=previous[i];
            if(slot<0 || busy[slot])continue;
            selected[i]=slot;
            busy[slot]=true;
            fadeOut[i]=!priority[i];
        }
        for(unsigned k=0,j=0;k<winners;++k){
            const unsigned i=order[k];
            if(selected[i]>=0)continue;
            while(j<budget && busy[j])++j;
            if(j==budget)break;
            busy[j]=true;
            selected[i]=int(j++);
        }
        std::fill_n(old,slots,Slot{});
        for(unsigned i=0;i<p.count;++i){
            const auto &m=p.voice[i];
            if(m.channels<1 || m.channels>2)continue;
            const int slot=selected[i];
            if(slot>=0){
                if(!fadeOut[i])old[slot]={true,m.id};
                position(frame,unsigned(slot),m);
            }
            const auto side=pair(location(m.aed).az);
            for(unsigned k=0;k<m.channels;++k){
                const float gain=sane(m.gain[k])*(m.channels==2?.70710678f:1.f);
                const float lfe=sane(m.lfe[k]);
                const float l=sane(m.front[k]),r=sane(m.front[2+k]);
                for(unsigned f=0;f<p.frames;++f){
                    float *dst=out+channels*f;
                    const float sample=sane(p.pcm[i][k][f]);
                    dst[3]+=sample*lfe;
                    if(m.bus==WORLD_3D){
                        float value=sample*gain;
                        if(slot>=0){
                            const float t=float(f+1)/p.frames;
                            const float mix=fadeOut[i]?1.f-t:previous[i]<0?t:1.f;
                            dst[bed+slot]+=value*mix;
                            value*=1.f-mix;
                        }
                        dst[side.a]+=side.x*value;
                        dst[side.b]+=side.y*value;
                    }else if(m.bus==DIALOGUE_CENTER && m.channels==1)dst[2]+=sample*gain;
                    else if(m.bus!=LFE_DIRECT){
                        dst[0]+=sample*l;
                        dst[1]+=sample*r;
                    }
                }
            }
        }
        for(unsigned i=0;i<frame.count;++i)if(!frame.data[i].used)frame.xyz[3*i+2]=-1.f;
    }
};

inline bool parse(const wchar_t *s,sockaddr_storage &addr,int &size){
    if(!s || !*s || wcsnlen(s,80)>=80)return false;
    const bool v6=*s==L'[';
    if(v6)++s;
    const wchar_t *end=wcschr(s,v6?L']':L':');
    if(!end || end==s || end-s>=64 || (v6 && end[1]!=L':'))return false;
    wchar_t host[64]{};
    std::wmemcpy(host,s,end-s);
    const auto *p=end+(v6?2:1);
    unsigned port=0;
    for(;*p;++p){
        if(*p<L'0' || *p>L'9')return false;
        port=port*10+unsigned(*p-L'0');
        if(port>65535)return false;
    }
    if(!port)return false;
    addr={};
    if(v6){
        auto &a=reinterpret_cast<sockaddr_in6&>(addr);
        a.sin6_family=AF_INET6;a.sin6_port=htons(u_short(port));
        size=sizeof a;
        return InetPtonW(AF_INET6,host,&a.sin6_addr)==1 && !IN6_IS_ADDR_UNSPECIFIED(&a.sin6_addr) &&
               !IN6_IS_ADDR_MULTICAST(&a.sin6_addr) && !IN6_IS_ADDR_V4MAPPED(&a.sin6_addr);
    }
    auto &a=reinterpret_cast<sockaddr_in&>(addr);
    a.sin_family=AF_INET;a.sin_port=htons(u_short(port));
    size=sizeof a;
    if(InetPtonW(AF_INET,host,&a.sin_addr)!=1)return false;
    const unsigned octet=ntohl(a.sin_addr.s_addr)>>24;
    return octet>0 && octet<224;
}

// Immediate OSC bundles stay below 1200 bytes. The bed is on ASIO outputs
// 1-8, /adm/obj/1/aed follows output 9, and so on. No game or voice IDs.
struct Bundle {
    BYTE wire[1200]{};
    unsigned size{};
    void word(unsigned x){
        wire[size++]=BYTE(x>>24);wire[size++]=BYTE(x>>16);
        wire[size++]=BYTE(x>>8);wire[size++]=BYTE(x);
    }
    void number(float x){
        unsigned bits;
        std::memcpy(&bits,&x,sizeof bits);
        word(bits);
    }
    void begin(){
        std::memcpy(wire,"#bundle",8);size=8;
        word(0);word(1);
    }
    bool add(unsigned id,const Position &v){
        if(!id || id>slots)return false;
        char address[24]{};
        const int len=std::snprintf(address,sizeof address,"/adm/obj/%u/aed",id);
        if(len<0 || len>=int(sizeof address))return false;
        const unsigned bytes=(unsigned(len)+4)&~3u;
        // Both scalar parameters fit with their padded address and type.
        if(size+4+bytes+20+2*36>sizeof wire)return false;
        word(bytes+20);
        std::memcpy(wire+size,address,bytes);size+=bytes;
        std::memcpy(wire+size,",fff\0\0\0",8);size+=8;
        number(v.azimuth);number(v.elevation);number(v.distance);
        const auto scalar=[&](const char* param,float value){
            char path[24]{};
            unsigned n=unsigned(std::snprintf(path,sizeof path,"/adm/obj/%u/%s",id,param));
            unsigned padded=(n+4)&~3u;
            word(padded+8);
            std::memcpy(wire+size,path,padded);size+=padded;
            std::memcpy(wire+size,",f\0",4);size+=4;
            number(value);
        };
        scalar("w",v.spread);
        // Voice gain already lives in PCM. Applying it twice would attenuate
        // quiet voices. Mute released objects until the next slot assignment.
        scalar("gain",v.used?1.f:0.f);
        return true;
    }
};

struct Sender {
    sockaddr_storage addr{};
    int length{};
    SOCKET socketHandle=INVALID_SOCKET;
    Latest<Frame> pending;
    std::atomic<unsigned> serial{};
    std::atomic<bool> running{};
    HANDLE worker{},quit{};
    bool winsock{};
    static unsigned __stdcall run(void *ctx){
        auto &s=*static_cast<Sender*>(ctx);
        Frame prior{};
        unsigned seen=0,fails=0,stamp=0;
        Bundle b;
        const auto send=[&]{
            return b.size==16 || sendto(s.socketHandle,reinterpret_cast<const char*>(b.wire),
                int(b.size),0,reinterpret_cast<const sockaddr*>(&s.addr),s.length)==int(b.size);
        };
        while(WaitForSingleObject(s.quit,5)==WAIT_TIMEOUT){
            const unsigned tick=s.serial.load();
            if(tick==seen)continue;
            seen=tick;
            const auto &cur=s.pending.get();
            const unsigned now=GetTickCount();
            const bool refresh=!stamp || now-stamp>=500 || fails;
            b.begin();
            bool ok=true;
            for(unsigned i=0;i<std::max(cur.count,prior.count);++i){
                const auto &v=cur.data[i],&p=prior.data[i];
                if((!v.used && !p.used) || (!refresh && v.used && p.used && std::abs(v.spread-p.spread)<.001f && std::abs(v.azimuth-p.azimuth)<.1f &&
                   std::abs(v.elevation-p.elevation)<.1f && std::abs(v.distance-p.distance)<.001f))continue;
                if(!b.add(i+1,v)){
                    if(!send()){ok=false;break;}
                    b.begin();
                    if(!b.add(i+1,v)){ok=false;break;}
                }
                prior.data[i]=v;
            }
            if(ok && send()){
                for(unsigned i=0;i<prior.count;++i)if(!cur.data[i].used)prior.data[i]={};
                prior.count=cur.count;
                if(refresh)stamp=now;
                fails=0;
            }else if(++fails>=12)break;
        }
        s.running=false;
        return 0;
    }
    void stop(){
        running=false;
        if(worker){
            SetEvent(quit);WaitForSingleObject(worker,INFINITE);
            CloseHandle(worker);worker=nullptr;
        }
        if(quit){CloseHandle(quit);quit=nullptr;}
        if(socketHandle!=INVALID_SOCKET){closesocket(socketHandle);socketHandle=INVALID_SOCKET;}
        if(winsock){WSACleanup();winsock=false;}
    }
    bool start(const wchar_t *ip){
        WSADATA ws{};
        if(WSAStartup(MAKEWORD(2,2),&ws))return false;
        winsock=true;
        if(!parse(ip,addr,length)){stop();return false;}
        socketHandle=socket(addr.ss_family,SOCK_DGRAM,IPPROTO_UDP);
        u_long nonblocking=1;
        if(socketHandle==INVALID_SOCKET || ioctlsocket(socketHandle,FIONBIO,&nonblocking) ||
            !(quit=CreateEventW(nullptr,TRUE,FALSE,nullptr))){stop();return false;}
        serial=0;running=true;
        worker=reinterpret_cast<HANDLE>(_beginthreadex(nullptr,0,run,this,0,nullptr));
        if(!worker){stop();return false;}
        return true;
    }
    void publish(const Frame &frame)noexcept{
        pending.send(frame);
        serial.fetch_add(1,std::memory_order_release);
    }
};
}

struct Objects {
private:
    adm_detail::Mixer mixer;
    adm_detail::Sender sender;
    Device asio;
    WinObjects windows;
    unsigned width{};
    bool adm{};
    unsigned pending{};
public:
    ~Objects(){stop();}
    void stop(){
        width=pending=0;
        sender.stop();asio.stop();windows.stop();
        mixer={};
    }
    bool start(bool useAdm,const wchar_t *driver,const wchar_t *ipPort,unsigned channels){
        stop();
        adm=useAdm;
        if(adm){
            if(channels<=adm_detail::bed || channels>MaxPins ||
               !sender.start(ipPort) || !asio.start(true,driver,channels,Rate)){
                stop();return false;
            }
            width=channels;
        }else{
            if(!windows.start())return false;
            width=adm_detail::bed+windows.objects();
        }
        return true;
    }
    void render(const Packet &b,float *out,unsigned count)noexcept{
        pending=0;
        if(!out || !b.frames || b.frames>Quantum || count>MaxPins)return;
        if(!width || count!=width || b.count>MaxVoices){
            std::fill_n(out,b.frames*count,0.f);return;
        }
        mixer.render(b,out,width);
        pending=b.frames;
    }
    bool push(const float *limited,unsigned frames)noexcept{
        if(!limited || !pending || frames!=pending)return false;
        pending=0;
        if(!adm)return windows.push(limited,frames,mixer.frame.xyz,mixer.frame.count);
        if(!sender.running.load() || !asio.push(limited,frames))return false;
        sender.publish(mixer.frame);
        return true;
    }
    bool healthy()const noexcept{
        return width && (adm?(sender.running.load() && asio.healthy()):windows.healthy());
    }
    unsigned latencyFrames()const noexcept{return adm?asio.latencyFrames():windows.latencyFrames();}
    unsigned droppedFrames()const noexcept{return adm?asio.droppedFrames():windows.droppedFrames();}
    unsigned channels()const noexcept{return width;}
};
}
