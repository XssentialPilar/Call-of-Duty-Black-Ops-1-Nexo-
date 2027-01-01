// Each PC has a separate ICE route, even with a shared room invitation.
// Neither STUN nor an invitation code is a substitute for the DTLS handshake.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define JUICE_STATIC
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <iphlpapi.h>
#ifndef SECURITY_WIN32
#define SECURITY_WIN32
#endif
#include <security.h>
#include <schannel.h>
#include <winhttp.h>
#include <shlwapi.h>
#include <xmllite.h>
#undef small
#include <string>
#include <cwchar>
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "xmllite.lib")
#include <bcrypt.h>
#include <wincrypt.h>
#include <wincred.h>
#include <ncrypt.h>
#include <cstdlib>
#include "bo1_admission.h"
#include "bo1_ingress.h"
#include "bo1_network_version.h"
#pragma comment(lib, "Crypt32.lib")
#pragma comment(lib, "Ncrypt.lib")
#include <juice/juice.h>
#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <deque>
#include <vector>
#include <algorithm>
#include "bo1_lan.h"
#include "bo1_dtls.h"
#include "bo1_path_policy.h"
#include "bo1_host_pacing.h"
#include "bo1_p2p.h"
#if defined(BO1_LOCAL_MODULES) && !defined(NEXO_TEST_KEY)
#include <win32/bo1_local.h>
#endif

namespace NexoLan::Ice {
namespace RoomPort {bool internetAddress(uint32_t ip);}
namespace {
using Byte=unsigned char;
using Secret=std::array<Byte,32>;
constexpr unsigned header=10, fragment=Pacing::mtu-header, maxWire=Dtls::maxDatagram;
static_assert(header+fragment==1180);
#if defined(NEXO_LOCAL_ROUTE_FIXTURE) && !defined(NEXO_TEST_KEY)
#error Local route fixtures require an isolated QA build.
#endif
constexpr unsigned limitAddresses=11;
struct Wipe {
    void *data;
    size_t size;
    ~Wipe(){SecureZeroMemory(data,size);}
};
bool hash(const Secret &secret,const Byte *bytes,unsigned length,Secret &out){
    BCRYPT_ALG_HANDLE provider=nullptr;
    if(BCryptOpenAlgorithmProvider(&provider,BCRYPT_SHA256_ALGORITHM,nullptr,BCRYPT_ALG_HANDLE_HMAC_FLAG)<0)return false;
    bool ok=BCryptHash(provider,const_cast<Byte*>(secret.data()),unsigned(secret.size()),
                       const_cast<Byte*>(bytes),length,out.data(),unsigned(out.size()))>=0;
    BCryptCloseAlgorithmProvider(provider,0);
    return ok;
}
#include "bo1_invite.inl"
#include "bo1_bridge_socket.inl"
#include "bo1_bridge.inl"
#include "bo1_turn.inl"
// Binary ICE payload. On the wire both directions have an authenticated
// envelope or an OAEP label tied to the intended recipient's request.
constexpr unsigned common=3+12, auth=16;
struct Code {
    Byte bytes[318]{};
    ~Code(){SecureZeroMemory(bytes,sizeof bytes);}
};
bool digit(char c){return letterOrDigit(c) || c=='/' || c=='+';}
bool addressOK(const Byte *a,unsigned n){
    // Accept numeric public unicast and private LAN routes only. Never
    // advertise the carrier's shared NAT space as a reachable LAN.
    if(n==16){
        if((a[0]&0xfe)==0xfc)return true;
        if((a[0]&0xe0)!=0x20)return false;
        return !(a[0]==0x20 && a[1]==1 && a[2]==0x0d && a[3]==0xb8);
    }
    if(n!=4 || a[3]==255)return false;
    uint32_t ip=0;std::memcpy(&ip,a,4);
    return RoomPort::internetAddress(ip) || a[0]==10 || (a[0]==172 && (a[1]&240)==16) ||
        (a[0]==192 && a[1]==168);
}
struct AdvertisedRoutes {
    bool v4=false,v6=false;
    // At most one externally useful endpoint per family. A mapped port
    // wins over individual adapters. Offline links retain LAN discovery.
    bool include(const Byte *a,unsigned len){
        uint32_t ip=0;std::memcpy(&ip,a,4);
        const bool publicAddress=len==4?RoomPort::internetAddress(ip):(a[0]&0xe0)==0x20;
        if(!publicAddress)return !v4 && !v6;
        bool &present=len==4?v4:v6;
        if(present)return false;
        // A modified EUI-64 can reveal a hardware-derived identifier.
        if(len==16 && v4 && a[11]==0xff && a[12]==0xfe)return false;
        present=true;
        return true;
    }
};
bool encode(const char *sdp,bool offer,const Byte *id,const Secret &secret,Byte *out,unsigned &length,
            bool minimize=false){
    Code code;
    auto *b=code.bytes;
    b[0]=offer?1:2;b[1]=Byte(seats);
    std::memcpy(b+3,id,12);
    unsigned used=common;
    if(offer){std::memcpy(b+used,secret.data(),32);used+=32;}
    char user[5]{},pwd[23]{};
    Wipe wipe{pwd,sizeof pwd};
    if(sscanf_s(sdp,"a=ice-ufrag:%4s a=ice-pwd:%22s",user,5u,pwd,23u)!=2 ||
       std::strlen(user)!=4 || std::strlen(pwd)!=22)return false;
    std::memcpy(b+used,user,4);std::memcpy(b+used+4,pwd,22);used+=26;
    // A machine with many adapters must not fill the link with private
    // addresses before its mapped port or native Internet routes are encoded.
    AdvertisedRoutes routesOut;
    const auto first=used;
    for(int priority=0;priority<4;++priority){
        const bool reflexive=priority==0;
        for(auto line=sdp;line && b[2]<limitAddresses;){
            auto p=line;
            line=std::strstr(line,"\r\n");
            if(line)line+=2;
            char ip[64]{},type[10]{};
            unsigned port=0;
            if(sscanf_s(p,"a=candidate:%*s 1 UDP %*u %63s %u typ %9s",ip,64u,&port,type,10u)!=3 ||
               std::strcmp(type,reflexive?"srflx":"host") || port<1024 || port>65535)continue;
            const unsigned len=std::strchr(ip,':')?16:4;
            Byte address[16]{};
            if(InetPtonA(len==4?AF_INET:AF_INET6,ip,address)!=1 || !addressOK(address,len))continue;
            uint32_t v4=0;std::memcpy(&v4,address,4);
            if(!reflexive && priority!=(len==4 && RoomPort::internetAddress(v4)?1:
                                      len==16 && (address[0]&0xe0)==0x20?2:3))continue;
            if(reflexive && !(len==4?RoomPort::internetAddress(v4):(address[0]&0xe0)==0x20))continue;
            if(minimize && !routesOut.include(address,len))continue;
            bool duplicate=false;
            for(auto pos=first;pos<used;pos+=3+(b[pos]&~1u)){
                if((b[pos]&~1u)==len && unsigned(b[pos+1])*256+b[pos+2]==port &&
                   !std::memcmp(b+pos+3,address,len)){duplicate=true;break;}
            }
            if(duplicate)continue;
            std::memcpy(b+used+3,address,len);
            b[used]=Byte(len|unsigned(reflexive));b[used+1]=Byte(port>>8);b[used+2]=Byte(port);
            used+=len+3;++b[2];
        }
    }
    if(!b[2])return false;
    Secret mac{};Wipe scrub{mac.data(),mac.size()};
    if(!hash(secret,b,used,mac))return false;
    std::memcpy(b+used,mac.data(),auth);used+=auth;
    std::memcpy(out,b,used);
    length=used;return true;
}
bool decode(const Byte *b,unsigned n,bool offer,Byte *id,Secret &secret,char *sdp){
    if(n<common+(offer?32:0)+26+7+auth || n>sizeof(Code))return false;
    if(b[0]!=(offer?1:2) || b[1]!=seats || !b[2] || b[2]>limitAddresses)return false;
    n-=auth;
    unsigned pos=common;
    if(offer){std::memcpy(id,b+3,12);std::memcpy(secret.data(),b+pos,32);pos+=32;}
    else if(std::memcmp(id,b+3,12))return false;
    Secret mac{};Wipe scrub{mac.data(),mac.size()};
    if(!hash(secret,b,n,mac))return false;
    volatile unsigned diff=0;
    for(unsigned i=0;i<auth;++i)diff=diff|(mac[i]^b[n+i]);
    if(diff)return false;
    for(unsigned i=0;i<26;++i)if(!digit(char(b[pos+i])))return false;
    unsigned at=std::snprintf(sdp,JUICE_MAX_SDP_STRING_LEN,"a=ice-ufrag:%.4s\r\na=ice-pwd:%.22s\r\n",b+pos,b+pos+4);
    pos+=26;
    for(unsigned i=0;i<b[2];++i){
        if(n-pos<3)return false;
        unsigned size=b[pos]&~1u,port=unsigned(b[pos+1])*256+b[pos+2];
        bool reflexive=(b[pos]&1)!=0;
        pos+=3;
        if(port<1024 || n-pos<size || !addressOK(b+pos,size))return false;
        char ip[64]{};
        if(!InetNtopA(size==4?AF_INET:AF_INET6,b+pos,ip,sizeof ip))return false;
        pos+=size;
        int chars=std::snprintf(sdp+at,JUICE_MAX_SDP_STRING_LEN-at,
            "a=candidate:%u 1 UDP %u %s %u typ %s\r\n",i+1,
            (reflexive?1694498815u:2130706431u)-i*256,ip,port,
            reflexive?"srflx raddr 0.0.0.0 rport 0":"host");
        if(chars<0 || unsigned(chars)+48>=JUICE_MAX_SDP_STRING_LEN-at)return false;
        at+=unsigned(chars);
    }
    std::strcpy(sdp+at,"a=end-of-candidates\r\na=ice-options:ice2\r\n");
    return pos==n;
}
// Queue complete ciphertext only. A dropped fragment never blocks the next record.
struct Assembly {
    uint32_t seq=0,seen=0;
    unsigned size=0,mask=0;
    Byte data[maxWire];
};
// 1170 + 10 framing + 8 UDP + 40 IPv6 = 1228. Store normal commands
// inline and reuse the ring, including when a frame stalls during a map load.
struct Datagram {
    Byte small[fragment];
    std::unique_ptr<Byte[]> large;
    int size=0;
    Paths::Path path=Paths::None;
    Paths::Time received=0;
    uint64_t order=0;
    bool control=false;
    Byte *storage(){return size>int(fragment)?large.get():small;}
};
// Credits are local to one peer and one transport. Charge fragments before
// assembly, and Web envelopes before decryption. No clock comes from the wire.
template<unsigned rate,unsigned burst>
struct ReceiveBudget {
    unsigned credit=burst*1000;
    Paths::Time last=0;
    bool allow(Paths::Time now,unsigned units=1){
        if(now>last){
            const auto elapsed=(std::min)(now-last,Paths::Time(1000));
            credit=(std::min)(burst*1000,credit+unsigned(elapsed)*rate);
            last=now;
        }
        if(units>credit/1000)return false;
        credit-=units*1000;
        return true;
    }
};
// A shared pool retains the full burst capacity for a single usable path.
// A busy path can replace its own old traffic but cannot erase a backup's
// first records. Keep arrival order normally and rotate paths under pressure.
struct ReceiveQueue {
    static constexpr unsigned capacity=64;
    struct Lane {
        Byte slots[capacity]{};
        unsigned head=0,used=0,signals=0;
        Byte front()const{return slots[head];}
    } lanes[Paths::count]{};
    Datagram ring[capacity]{};
    Byte spare[capacity]{};
    unsigned used=0,cursor=0;
    uint64_t serial=0;
    ReceiveQueue(){for(unsigned i=0;i<capacity;++i)spare[i]=Byte(i);}
    void release(Lane &lane){
        const auto index=lane.front();
        if(ring[index].control)--lane.signals;
        lane.head=(lane.head+1)%capacity;
        --lane.used;spare[--used]=index;
    }
    void push(const Byte *p,unsigned size,Paths::Path path,bool control,Paths::Time arrived){
        if(!p || !size || size>maxWire || path>=Paths::count)return;
        auto &lane=lanes[path];
        if(control){
            if(lane.signals>=8 || size!=Paths::wireSize || !Dtls::isProtected(p,size))return;
        }else{
            // Only reject impossible envelopes. The DTLS owner still checks
            // every handshake, record, replay window and authenticated signal.
            const bool record=Dtls::isRecord(p,size);
            if(!record && !(size==120 && !std::memcmp(p,NexoVersion::hello,8) &&
               p[8]==seats && !p[11] && getRoomInt(p+52)==NexoVersion::release) &&
               !Dtls::isExchange(p,size))return;
        }
        if(used==capacity){
            Lane *victim=&lane;
            if(lane.used<8)for(auto &l:lanes)if(l.used>victim->used)victim=&l;
            release(*victim);
        }
        const auto index=spare[used];
        auto &slot=ring[index];
        if(size>fragment && !slot.large){
            slot.large.reset(new(std::nothrow) Byte[maxWire]);
            if(!slot.large)return;
        }
        slot.size=int(size);slot.order=++serial;
        slot.path=path;slot.received=arrived;slot.control=control;
        std::memcpy(slot.storage(),p,size);
        lane.slots[(lane.head+lane.used)%capacity]=index;
        ++used;++lane.used;
        if(control)++lane.signals;
    }
    // The caller keeps the queue mutex until the returned bytes are copied.
    Datagram *pop(){
        if(!used)return nullptr;
        Datagram *next=nullptr;
        for(unsigned k=0;k<Paths::count;++k){
            auto &l=lanes[(cursor+k)%Paths::count];
            if(!l.used)continue;
            auto &front=ring[l.front()];
            if(!next || front.order<next->order)next=&front;
            if(used>=capacity/2)break;
        }
        cursor=(next->path+1)%Paths::count;
        release(lanes[next->path]);
        return next;
    }
};
// Ice::receive and secureReceive are consecutive calls on the same thread.
// Associate a timestamp/path only with this buffer, never with an address
// supplied in a packet. The TLS owner confirms authenticity before use.
struct Ingress {
    Endpoint peer{};
    const Byte *wire=nullptr;
    unsigned length=0;
    Paths::Path path=Paths::None;
    Paths::Time received=0;
    bool control=false;
};
thread_local Ingress ingress;
struct Adaptive {
    // A short gap at 60 Hz can span several game writes. Keep a fixed-size
    // window of ciphertext, never a growing queue of old player inputs.
    struct Recent {
        Byte wire[1536]{};
        unsigned size=0;
        uint32_t serial=0;
        Paths::Time sent=0;
        Paths::Path path=Paths::None;
    } recent[6];
    unsigned head=0,used=0;
    bool eligible=false,capable=false,remoteTurn=false,routeKnown=false;
    Paths::Policy policy{};
    std::shared_ptr<Turn::Account> account;
    std::unique_ptr<Turn::Leg> leg;
    Secret key{};
    unsigned generation=0,failures=0;
    Paths::ID nextId[Paths::count]{};
    Paths::Time created=0,next=0,inspect=0,attempt=0;
    ~Adaptive(){Turn::Leg::stop(leg);SecureZeroMemory(key.data(),key.size());}
};
// Local lifetime only. This counter never goes into a URL, packet or log.
std::atomic<uint64_t> nextRouteInstance{1};
Pacing::Host upload;
struct LinkIce {
    Pacing::Queue paced;
    bool flush(uint32_t now);
    const uint64_t instance=nextRouteInstance.fetch_add(1,std::memory_order_relaxed);
    juice_agent_t *agent=nullptr;
    std::unique_ptr<Bridge::Peer> bridge;
    unsigned epoch=0;
    bool hasProbe=false,gotHint=false;
    Byte probe[Bridge::probeSize]{};
    unsigned hints=0;
    uint64_t nextHint=0;
    std::atomic<int> state{JUICE_STATE_DISCONNECTED};
    std::atomic<bool> gathered{false};
    bool hosting=false,started=false,stun=false,established=false;
    bool bootstrap=false; // address-free invitation, ICE only inside authenticated DTLS
    bool relayOnly=false; // immutable once the room starts, never a route score
    uint32_t created=GetTickCount(),checking=0,serial=0;
    unsigned checkLimit=roomCheckMs;
    Adaptive paths;
    bool checkFailed=false; // Latched on the menu thread, never by a transport callback.
    Secret secret{};
    Byte id[12]{};
    char remote[JUICE_MAX_SDP_STRING_LEN]{};
    std::mutex lock;
    ReceiveQueue incoming;
    // 250 game writes/s plus room for fragmentation and short frame stalls.
    // A path probe uses separate credits so game traffic cannot spend them.
    ReceiveBudget<768,128> traffic[Paths::count];
    ReceiveBudget<80,12> signals[2];
    ReceiveBudget<10,3> legacy;
    Assembly assemblies[2][4]{};
    // One local summary per association at teardown. Never log peer IDs,
    // addresses or keys, and never write files on the per-packet hot path.
    Paths::Time queuedMax=0;
    unsigned expiredInputs=0;
    bool localHost=false;
    ~LinkIce(){
#if defined(BO1_LOCAL_MODULES) && !defined(NEXO_TEST_KEY)
        const auto &policy=paths.policy;
        if(policy.enabled && policy.active!=Paths::None){
            const auto &q=policy.q[policy.active];
            const char *kind=policy.active==Paths::Web?"web":
                policy.active==Paths::Primary?"primary":q.turn?"turn":"alternate-udp";
            char summary[224];
            std::snprintf(summary,sizeof summary,
                "P2P %s lastRoute=%s lastRttMs=%u jitterMs=%u switches=%u maxQueueMs=%llu expiredInputs=%u",
                localHost?"host":"guest",kind,q.rtt,q.jitter,policy.switches,
                static_cast<unsigned long long>(queuedMax),expiredInputs);
            BO1_Trace(summary);
        }
#endif
        Turn::Leg::stop(paths.leg);
        if(agent)juice_destroy(agent);
        SecureZeroMemory(secret.data(),secret.size());
        SecureZeroMemory(remote,sizeof remote);
    }
    bool direct()const{
        const int s=state.load();
        return !relayOnly && started && (s==JUICE_STATE_CONNECTED || s==JUICE_STATE_COMPLETED);
    }
    bool connected()const{
        // Guest ready is set only by a valid Confirm matching the challenge.
        // Begin the usual secure handshake immediately. ICE keeps checking
        // for a direct upgrade in parallel with this confirmed transport.
        return direct() || (established && paths.policy.enabled && paths.leg && paths.leg->connected()) ||
               (started && bridge && bridge->ready);
    }
    bool failed()const{return state==JUICE_STATE_FAILED && !bridge;}
    void acceptHint(const Byte *bytes);
    void offerHint(uint64_t now);
    void updatePaths(Paths::Time now,Dtls &tls);
    void startLeg(Paths::Time now,unsigned generation);
    bool readSignal(Paths::Path path,const Byte *plain,Paths::Time arrived,Paths::Time now,Dtls &tls);
    void signal(Paths::Path path,bool reply,Paths::ID id,Paths::Time now,Dtls &tls);
    bool sendOn(Paths::Path path,const Byte *data,unsigned length,uint32_t sequence,bool control);
    bool transmit(const Byte *data,unsigned length);
    void rescue(Paths::Time now);
    void tickBridge(){
        auto &b=*bridge;
        if(relayOnly){b.tick(false);return;}
        const auto now=GetTickCount64();
        bool usable=direct();
        // Keep the older heartbeat only until the encrypted per-path probes
        // have been negotiated. Older clients keep their original behavior.
        if(b.ready && usable && !paths.policy.enabled){
            if(now>=b.probeDue){
                Byte wire[3+Bridge::probeSize]={0x90,'N',2};
                if(b.probe(wire+3))juice_send(agent,reinterpret_cast<const char*>(wire),sizeof wire);
                b.probeDue=now+300;
            }
            {
                std::lock_guard<std::mutex> guard(lock);
                if(hasProbe){hasProbe=false;b.hear(probe,now);}
            }
            usable=b.healthy(now);
        }
        if(paths.policy.enabled)usable=paths.policy.active!=Paths::Web;
        b.tick(usable);
        if(!bootstrap && !usable && b.ready && established && !hosting && !direct() && b.pipe->online)offerHint(now);
    }
    void relay(Bridge::Message &m){
        if(!bridge->matches(m) || m.body.size()>Bridge::overhead+Bridge::head+maxWire)return;
        const auto size=unsigned(m.body.size()-Bridge::overhead-Bridge::head);
        // Web access is serialized by routes, or owned by the pending lobby.
        if(!traffic[Paths::Web].allow(Bridge::clockMs(),(std::max)(1u,(size+fragment-1)/fragment)))return;
        bridge->read(m,[&](Byte kind,const Byte *bytes,unsigned n){
            if(relayOnly && kind!=Bridge::Record)return;
            if(kind==Bridge::Hint){if(!bootstrap)acceptHint(bytes);return;}
            std::lock_guard<std::mutex> guard(lock);
            incoming.push(bytes,n,Paths::Web,kind==Bridge::Signal,m.time);
        });
    }
    void packet(const Byte *p,size_t n,Paths::Path path=Paths::Primary){
        if(!p || path>Paths::Alternate)return;
        if(n==3+Paths::wireSize && p[0]==0x90 && p[1]=='N' && p[2]==3){
            std::lock_guard<std::mutex> guard(lock);
            const auto now=Bridge::clockMs();
            if(signals[path].allow(now))incoming.push(p+3,Paths::wireSize,path,true,now);
            return;
        }
        if(path==Paths::Primary && n==3+Bridge::probeSize && p[0]==0x90 && p[1]=='N' && p[2]==2){
            std::lock_guard<std::mutex> guard(lock);
            if(!legacy.allow(Bridge::clockMs()))return;
            std::memcpy(probe,p+3,sizeof probe);hasProbe=true;
            return;
        }
        if(n<=header || n>header+fragment || p[0]!=0x90 || p[1]!='N' || p[2]!=1)return;
        const unsigned part=p[3],size=unsigned(p[4])*256+p[5],offset=fragment*part;
        if(size>maxWire || offset>=size || n-header!=(std::min)(fragment,size-offset))return;
        const uint32_t seq=getRoomInt(p+6);
        std::lock_guard<std::mutex> guard(lock);
        const auto arrived=Bridge::clockMs();
        if(!traffic[path].allow(arrived))return;
        if(size>fragment){
            auto &a=assemblies[path][seq%4];
            const auto now=uint32_t(arrived);
            if(!a.mask || a.seq!=seq || now-a.seen>750){
                a.seq=seq;a.seen=now;a.mask=0;a.size=size;
            }
            if(size!=a.size || (a.mask&(1u<<part)))return;
            std::memcpy(a.data+offset,p+header,n-header);
            a.mask|=1u<<part;
            if(a.mask!=(1u<<((size+fragment-1)/fragment))-1)return;
            a.mask=0;p=a.data;
        }else p+=header;
        incoming.push(p,size,path,false,arrived);
    }
};
std::mutex routes;
std::unique_ptr<LinkIce> pending;
std::unique_ptr<LinkIce> peers[seats];
std::atomic<bool> roomHost{false},roomGuest{false};
std::atomic<unsigned> liveMask{0};
unsigned roundRobin=0;
Paths::Time bridgePollDue=0;
int slot(uint32_t ip){return int(ip-host.ip);}
LinkIce *route(Endpoint ep){
    return virtualPeer(ep.ip) && slot(ep.ip)<seats && ep.port==host.port ? peers[slot(ep.ip)].get() : nullptr;
}
}
bool active(){return roomHost.load() || liveMask.load()!=0;}
bool live(uint32_t ip){return virtualPeer(ip) && (liveMask.load()&(1u<<slot(ip)))!=0;}
int count(){
    std::lock_guard<std::mutex> guard(routes);
    int n=0;
    for(const auto &p:peers)if(p && p->connected())++n;
    return n;
}
// UI lifecycle and invitations only run on the main thread.
namespace {
// Invitation state belongs to the menu thread. Only kept ICE routes are
// visible to the network thread. A new pass never clears lobby admissions.
Admission admissions;
struct Exchange {
    Pass pass{};
    Secret tokens[2]{};
    ReturnKey reply{};
    std::shared_ptr<Credential> credential;
    Grant *grant=nullptr;
    unsigned failures=0;
    bool opened=false,receipt=false;
    // Only while a shared join is pending. Never re-read the OS clipboard.
    char sharedCode[maxCode]{};
    bool publicRoute=false;
    char displayed[maxCode]{};
    Phase displayedStage=Phase::Idle;
    void clearDisplay(){
        SecureZeroMemory(displayed,sizeof displayed);
        displayedStage=Phase::Idle;
    }
    ~Exchange(){
        SecureZeroMemory(sharedCode,sizeof sharedCode);
        clearDisplay();
        SecureZeroMemory(tokens,sizeof tokens);
        SecureZeroMemory(reply.data(),reply.size());
    }
};
std::unique_ptr<Exchange> exchange;
bool gather(LinkIce &p,bool mux=false,const char *user=nullptr,const char *pwd=nullptr,const char *remote=nullptr){
    if(p.relayOnly)return false;
    juice_set_log_level(JUICE_LOG_LEVEL_NONE);
    juice_config_t config{};
    // libjuice 1.7.6 POLL can close an agent socket during WSAPoll on
    // Windows. THREAD interrupts and joins its reader before closesocket.
    // MUX already joins before releasing the shared room listener.
    config.concurrency_mode=mux?JUICE_CONCURRENCY_MODE_MUX:JUICE_CONCURRENCY_MODE_THREAD;
    if(p.stun){config.stun_server_host="stun.cloudflare.com";config.stun_server_port=3478;}
    config.user_ptr=&p;
    config.cb_state_changed=[](juice_agent_t*,juice_state_t s,void *u){static_cast<LinkIce*>(u)->state=s;};
    config.cb_gathering_done=[](juice_agent_t*,void *u){static_cast<LinkIce*>(u)->gathered=true;};
    config.cb_recv=[](juice_agent_t*,const char *buf,size_t n,void *u){
        static_cast<LinkIce*>(u)->packet(reinterpret_cast<const Byte*>(buf),n);
    };
    p.agent=juice_create(&config);
    if(!p.agent)return false;
    if(user && juice_set_local_ice_attributes(p.agent,user,pwd)!=JUICE_ERR_SUCCESS)return false;
    if(remote && juice_set_remote_description(p.agent,remote)!=JUICE_ERR_SUCCESS)return false;
    return juice_gather_candidates(p.agent)==JUICE_ERR_SUCCESS;
}
}
#include "bo1_room_port.inl"
#include "bo1_paths.inl"
// If unsolicited UDP was filtered, both peers can now send ICE checks at
// once. Only allow one public, numeric candidate from an authenticated
// player. Never pass a remote SDP fragment, hostname or LAN address here.
void LinkIce::acceptHint(const Byte *bytes){
    if(relayOnly || !agent || !hosting || !established || gotHint || direct())return;
    uint32_t ip=0;std::memcpy(&ip,bytes,4);
    const unsigned port=unsigned(bytes[4])*256+bytes[5];
    char address[INET_ADDRSTRLEN]{};
    if(port<1024 || !RoomPort::internetAddress(ip) ||
       !InetNtopA(AF_INET,&ip,address,sizeof address))return;
    char line[128]{};
    std::snprintf(line,sizeof line,"a=candidate:guest 1 UDP 1694498815 %s %u typ srflx raddr 0.0.0.0 rport 0",address,port);
    gotHint=true;
    juice_add_remote_candidate(agent,line);
}
void LinkIce::offerHint(uint64_t now){
    if(relayOnly || !agent || hints>=3 || now<nextHint || !gathered)return;
    ++hints;nextHint=now+1200;
    char sdp[JUICE_MAX_SDP_STRING_LEN]{};Wipe wipe{sdp,sizeof sdp};
    if(juice_get_local_description(agent,sdp,sizeof sdp)!=JUICE_ERR_SUCCESS)return;
    RoomPort::Candidates c;c.scan(sdp,0);
    if(!c.reflex.port)return;
    Byte hint[6]{};
    std::memcpy(hint,&c.reflex.ip,4);hint[4]=Byte(c.reflex.port>>8);hint[5]=Byte(c.reflex.port);
    bridge->send(Bridge::Hint,hint,sizeof hint);
}
// Menu-thread only. Diagnostics never retain clipboard contents or addresses.
static LinkIssue lastIssue=LinkIssue::None;
LinkIssue linkIssue(){return lastIssue;}
static bool reject(LinkIssue reason){lastIssue=reason;return false;}
const char *linkMessage(bool es){
    switch(lastIssue){
    case LinkIssue::Clipboard:return es?"Portapapeles ocupado o vacio. Copia el enlace otra vez.":"Clipboard busy or empty. Copy the link again.";
    case LinkIssue::Version:return es?"Version incompatible. Usen NEXO 1.4.2-s2 y generen otro enlace.":
        "Version mismatch. Use NEXO 1.4.2-s2 on both PCs and create a new link.";
    case LinkIssue::Multiple:return es?"Copia un solo enlace de NEXO.":"Copy one NEXO link at a time.";
    case LinkIssue::WrongMode:return zombies?
        (es?"Enlace de Multijugador. Ambos deben estar en el mismo modo.":"Multiplayer link. Both players must use the same mode."):
        (es?"Enlace de Zombis. Ambos deben estar en el mismo modo.":"Zombies link. Both players must use the same mode.");
    case LinkIssue::NeedGuest:return es?"Necesitas el enlace /guest/ de tu amigo. Pidele que pulse Copiar enlace de invitado.":
        "Ask your friend to select Copy Guest Link. Paste their /guest/ link here.";
    case LinkIssue::NeedRoom:return es?"Pega el enlace /room/ del anfitrion. El enlace /guest/ se pega en F1.":
        "Paste the host's /room/ link here. The host pastes /guest/ links under F1.";
    case LinkIssue::Busy:return es?"Ya hay un intento en curso. Espera su resultado.":"Another attempt is in progress. Wait for the result.";
    case LinkIssue::Capacity:return es?"Sin plazas disponibles. Hay conexiones activas o pendientes.":"No free seats. Connections are active or pending.";
    case LinkIssue::Duplicate:return es?"Ese enlace ya se esta usando.":"That link is already in use.";
    case LinkIssue::Privacy:return es?"Solo puente necesita un enlace privado de sala y acceso a Internet.":"Bridge only requires a private room link and Internet access.";
    case LinkIssue::BridgeUnavailable:return es?"Puente no disponible. No se intento una conexion directa.":"Bridge unavailable. No direct connection attempted.";
    case LinkIssue::Transport:return es?"Enlace valido. No se pudo iniciar la ruta UDP. Revisa la red.":"Valid link. Could not start the UDP route. Check your network.";
    default:return es?"Enlace incompleto o alterado. Copia solo el enlace original.":"Incomplete or altered link. Copy only the original link.";
    }
}
static bool normalize(const char *text,char (&code)[maxCode]);
#include "bo1_shared_room.inl"
void cancel(){
    if(pending)roomGuest=false;
    if(exchange && exchange->grant){
        auto &g=*exchange->grant;
        if(g.state==Grant::Preparing)g={};
        else if(g.state!=Grant::Consumed)g.state=Grant::Blocked;
    }
    exchange.reset();
    pending.reset();
}
void reset(){
    stopSharedRoom();
    cancel();
    admissions={};
    std::unique_ptr<LinkIce> retired[seats];
    {
        std::lock_guard<std::mutex> guard(routes);
        liveMask=0;
        roundRobin=0;bridgePollDue=0;
        for(int i=0;i<seats;++i)retired[i]=std::move(peers[i]);
    }
}
bool begin(bool asHost,bool stun,const char *input){
#ifndef NEXO_LOCAL_ROUTE_FIXTURE
    return reject(LinkIssue::Privacy);
#endif
    if(bridgeOnly())return reject(LinkIssue::Privacy);
    if(pending || (!asHost && active()) || (asHost && (live(host.ip) || count()>=seats-1)))return false;
    auto p=std::make_unique<LinkIce>();
    auto x=std::make_unique<Exchange>();
    p->hosting=asHost;p->stun=stun;
    if(asHost){
        DWORD n=sizeof(Pass);
        if(!parseLink(input,"pass",&x->pass,n) || n!=sizeof(Pass) || !validKey(x->pass.pub))return false;
        Grant g{};
        if(!digest(x->pass.pub.data(),rsaBlob,g.recipient))return false;
        g.request=x->pass.challenge;
        g.retries[0]=x->pass.proof[0];g.retries[1]=x->pass.proof[1];
        if(g.retries[0]==g.retries[1] || !randomBytes(p->secret.data(),32) ||
           !randomBytes(p->id,12) || !randomBytes(x->reply.data(),16))return false;
        x->grant=admissions.reserve(g);
        if(!x->grant)return false;
        if(!gather(*p)){*x->grant={};return false;}
    }else{
        if(!randomBytes(x->pass.challenge.data(),32))return false;
        for(unsigned i=0;i<2;++i){
            if(!randomBytes(x->tokens[i].data(),32) || !digest(x->tokens[i].data(),32,x->pass.proof[i]))return false;
        }
        x->credential=std::make_shared<Credential>();
        auto *job=new(std::nothrow) std::shared_ptr<Credential>(x->credential);
        if(!job || !TrySubmitThreadpoolCallback(prepareDevice,job,nullptr)){delete job;return false;}
    }
    pending=std::move(p);exchange=std::move(x);return true;
}
unsigned checkRemainingMs(){
    if(!pending || !pending->started || pending->checkFailed)return 0;
    const unsigned limit=sharedGuest()?pending->checkLimit:45000u;
    const unsigned elapsed=GetTickCount()-pending->checking;
    return elapsed<limit?limit-elapsed:0;
}
bool hostChallengeReceived(){
    return pending && exchange && exchange->sharedCode[0] && !pending->hosting &&
           !pending->checkFailed && pending->bridge && !pending->bridge->ready &&
           pending->bridge->proof!=Bridge::zero;
}
Phase phase(){
    if(!pending)return Phase::Idle;
    auto &p=*pending;auto &x=*exchange;
    if(p.started){
        // A late callback must never resurrect a failed or cancelled attempt.
        if(p.checkFailed || p.failed() || !checkRemainingMs()){
            p.checkFailed=true;
            return Phase::Failed;
        }
        if(p.bridge){
            pollGuestBridge(p);
            // Do not start a new handshake on an offline bridge. Already
            // admitted peers keep their association during short reconnects.
            if(!p.direct() && !p.bridge->pipe->online)return Phase::Checking;
        }
        return p.connected()?Phase::Connected:Phase::Checking;
    }
    if(p.hosting){
        auto &g=*x.grant;
        if(g.state!=Grant::Preparing && !g.current(GetTickCount64())){
            if(x.displayed[0])x.clearDisplay();
            return Phase::Blocked;
        }
    }else if(!x.opened){
        if(x.receipt)return Phase::Receipt;
        if(x.failures>=2)return Phase::Blocked;
        const int state=x.credential->ready.load();
        if(state<0)return Phase::Failed;
        if(!state)return Phase::Gathering;
        return Phase::Pass;
    }
    if(p.state==JUICE_STATE_FAILED || (!p.gathered && GetTickCount()-p.created>=35000))return Phase::Failed;
    return p.gathered?Phase::Code:Phase::Gathering;
}
unsigned seconds(){
    if(!exchange || !exchange->grant)return 0;
    const auto now=GetTickCount64();
    auto &g=*exchange->grant;
    return g.current(now)?unsigned((g.deadline-now+999)/1000):0;
}
unsigned attempt(){
    if(!exchange)return 0;
    if(exchange->grant)return exchange->grant->state==Grant::Correction?2:1;
    return exchange->failures+unsigned(!exchange->receipt);
}
static bool generateCode(char (&out)[maxCode]){
    const auto stage=phase();
    if(!pending)return false;
    auto &p=*pending;auto &x=*exchange;
    if(stage==Phase::Pass){
        x.pass.pub=x.credential->device.pub;
        return validKey(x.pass.pub) && linkText("pass",&x.pass,sizeof x.pass,out);
    }
    if(stage==Phase::Receipt)
        return linkText("retry",x.tokens[x.failures-1].data(),32,out);
    if(stage!=Phase::Code)return false;
    char sdp[JUICE_MAX_SDP_STRING_LEN]{};
    Wipe wipe{sdp,sizeof sdp};
    if(juice_get_local_description(p.agent,sdp,sizeof sdp)!=JUICE_ERR_SUCCESS)return false;
    Ticket ticket;
    unsigned len=0;
    if(!encode(sdp,p.hosting,p.id,p.secret,ticket.payload,len,p.stun))return false;
    if(p.hosting){
        if(len+16>sizeof ticket.payload)return false;
        std::memcpy(ticket.payload+len,x.reply.data(),16);
        Invitation value{};
        std::memcpy(value.tag,x.pass.challenge.data(),sizeof value.tag);
        return seal(x.pass,ticket,len+16,value.sealed) && linkText("join",&value,sizeof value,out) &&
               x.grant->issue(GetTickCount64());
    }
    Byte wire[sizeof ticket.payload+28]{};
    return response(true,x.reply,wire,ticket.payload,len) && linkText("accept",wire,len+28,out);
}
// Sealing uses fresh randomness. Keep exactly one presentation per stage:
// viewing, copying and retrying must all refer to the same bytes and deadline.
const char *visibleCode(){
    if(!exchange)return nullptr;
    auto &x=*exchange;
    const auto stage=phase();
    if(stage!=x.displayedStage && x.displayed[0])x.clearDisplay();
    if(stage!=Phase::Pass && stage!=Phase::Code && stage!=Phase::Receipt)return nullptr;
    if(x.displayedStage!=stage){
        if(!generateCode(x.displayed)){x.clearDisplay();return nullptr;}
        x.displayedStage=stage;
    }
    return x.displayed;
}
bool exportCode(char (&out)[maxCode]){
    const auto *s=visibleCode();
    if(!s){SecureZeroMemory(out,sizeof out);return false;}
    strcpy_s(out,s);
    return true;
}
void receiptSent(){
    if(exchange){exchange->receipt=false;exchange->clearDisplay();}
}
bool connect(const char *input){
    const auto stage=phase();
    if(!pending)return false;
    auto &p=*pending;auto &x=*exchange;
    Ticket ticket;
    if(stage==Phase::Pass){
        Invitation value{};
        DWORD n=sizeof value,length=0;
        // No attempt for unrelated clipboard data or a link for the other game.
        char s[40]{};prefix("join",s);
        if(!input || std::strncmp(input,s,std::strlen(s)))return false;
        const bool parsed=parseLink(input,"join",&value,n);
        if(parsed && n>=sizeof value.tag && std::memcmp(value.tag,x.pass.challenge.data(),sizeof value.tag))return false;
        if(!parsed || n!=sizeof value ||
           !unseal(x.pass,x.credential->device,value.sealed,ticket,length) || length<=16 ||
           !decode(ticket.payload,length-16,true,p.id,p.secret,p.remote)){
            SecureZeroMemory(p.secret.data(),p.secret.size());
            SecureZeroMemory(p.remote,sizeof p.remote);
            ++x.failures;x.receipt=true;
            return false;
        }
        std::memcpy(x.reply.data(),ticket.payload+length-16,16);
        x.clearDisplay();
        x.opened=true;p.created=GetTickCount();
        x.credential.reset();
        if(!gather(p)){p.state=JUICE_STATE_FAILED;return false;}
        return true;
    }
    if(stage!=Phase::Code)return false;
    if(p.hosting){
        if(!x.grant->current(GetTickCount64()))return false;
        Secret receipt{},proof{};Wipe wipe{receipt.data(),32};
        DWORD n=32;
        if(parseLink(input,"retry",receipt.data(),n) && n==32 && digest(receipt.data(),32,proof))
            return x.grant->mistake(GetTickCount64(),proof);
        Byte wire[sizeof ticket.payload+28]{};
        n=sizeof wire;
        if(!parseLink(input,"accept",wire,n) || n<=28 ||
           !response(false,x.reply,wire,ticket.payload,n-28) ||
           !decode(ticket.payload,n-28,false,p.id,p.secret,p.remote) ||
           !x.grant->redeem(GetTickCount64()))return false;
    }else if(input)return false;
    x.clearDisplay();
    p.started=true;p.checking=GetTickCount();
    if(juice_set_remote_description(p.agent,p.remote)!=JUICE_ERR_SUCCESS){
        p.state=JUICE_STATE_FAILED;return false;
    }
    SecureZeroMemory(p.remote,sizeof p.remote);
    SecureZeroMemory(x.reply.data(),x.reply.size());
    return true;
}
bool keep(){
    if(phase()!=Phase::Connected)return false;
    std::lock_guard<std::mutex> guard(routes);
    for(int i=pending->hosting?1:0;i<(pending->hosting?seats:1);++i){
        if(peers[i])continue;
        peers[i]=std::move(pending);exchange.reset();liveMask.fetch_or(1u<<i);
        return true;
    }
    return false;
}
// The invitation's random secret binds even an open lobby to the two PCs.
// Preserve the existing password derivation, J-PAKE and DTLS key confirmation.
bool admissionTag(Endpoint ep,const Byte *message,Byte *out){
    std::lock_guard<std::mutex> guard(routes);
    auto *p=route(ep);
    if(!p || p->established || !p->connected() || !message || !out)return false;
    // Derive a purpose-specific MAC key. The authenticated fields contain
    // flight, mode, server endpoint, guest nonce, room salt and release.
    constexpr auto &label=NexoVersion::admission;
    Secret key{},mac{};
    Wipe wipe{key.data(),key.size()},clean{mac.data(),mac.size()};
    if(!hash(p->secret,label,sizeof label-1,key) || !hash(key,message,56,mac))return false;
    std::memcpy(out,mac.data(),28);
    return true;
}
bool bindKey(Endpoint ep,Byte *key,size_t length,uint64_t instance){
    std::lock_guard<std::mutex> guard(routes);
    auto *p=route(ep);
    Secret mix{};Wipe wipe{mix.data(),mix.size()};
    if(!p || (instance && p->instance!=instance) || !key || p->established ||
       !p->connected() || length!=mix.size() || !hash(p->secret,key,unsigned(length),mix))return false;
    // Apply HKDF to the per-guest binding and stretched room password
    // before J-PAKE. This input is never used to encrypt the outer hello.
    constexpr char domain[]="admission-pake";
    return Dtls::deriveBridge(mix.data(),domain,sizeof domain-1,key);
}
// The DTLS association now owns this pair. Re-entering its retained lobby
// uses the same association and does not require a second invitation key.
uint64_t generation(Endpoint ep){
    std::lock_guard<std::mutex> guard(routes);
    auto *p=route(ep);
    return p && live(ep.ip)?p->instance:0;
}
bool established(Endpoint ep,uint64_t instance){
    std::lock_guard<std::mutex> guard(routes);
    if(auto *p=route(ep)){
        if(!instance || instance!=p->instance || !live(ep.ip) || (retiredMask.load()&(1u<<slot(ep.ip))))return false;
        if(sharedHost() && closedToNew && !p->established)return false;
        if(!p->relayOnly && !p->established && p->paths.eligible && Bridge::derive(p->secret,"poll",p->paths.key)){
            p->localHost=sharedHost();
            p->paths.created=Bridge::clockMs();
            p->paths.account=Turn::Account::load();
        }
        p->established=true;
        SecureZeroMemory(p->secret.data(),p->secret.size());
        return true;
    }
    return false;
}
bool send(Endpoint ep,const Byte *data,size_t n,uint64_t instance){
    if(!data || !n || n>maxWire)return false;
    std::lock_guard<std::mutex> guard(routes);
    auto *p=route(ep);
    if(!p || (instance && p->instance!=instance) || !p->connected())return false;
    return p->transmit(data,unsigned(n));
}
int receive(Endpoint &from,Byte *data,int capacity){
    ingress={};
    if(!active() || !data || capacity<1)return 0;
    std::lock_guard<std::mutex> guard(routes);
    // A single engine pass can consume many records. Do not drain another
    // 64/96 Web envelopes and tick all links for each UDP record it reads.
    const auto now=Bridge::clockMs();
    if(now>=bridgePollDue){
        bridgePollDue=now+2;
        if(peers[0] && peers[0]->bridge)pollGuestBridge(*peers[0]);
        else if(roomHost)pollHostRecords();
    }
    const auto mask=liveMask.load();
    const auto first=roundRobin;
    for(unsigned k=0;k<seats;++k){
        auto i=(first+k)%seats;
        auto *p=peers[i].get();
        // A callback may complete between service() and this poll. Leave its
        // first datagram queued until the main thread admits the route.
        if(!p || !(mask&(1u<<i)) || !p->connected())continue;
        if(!p->paced.empty())p->flush(uint32_t(now));
        std::lock_guard<std::mutex> lock(p->lock);
        auto *packet=p->incoming.pop();
        if(!packet)continue;
        const int length=packet->size;
        roundRobin=(i+1)%seats;
        if(length<=capacity){
            std::memcpy(data,packet->storage(),length);
            from={host.ip+i,host.port};
            ingress={from,data,unsigned(length),packet->path,packet->received,packet->control};
            return length;
        }
    }
    return 0;
}
static bool copyLink(const char *code,unsigned expectedSequence=0){
    if(!code || !*code)return false;
    auto owner=GetActiveWindow();
    if(!owner){
        DWORD pid=0;
        owner=GetForegroundWindow();
        if(!owner || !GetWindowThreadProcessId(owner,&pid) || pid!=GetCurrentProcessId())return false;
    }
    if(!OpenClipboard(owner))return false;
    // A delayed copy must never overwrite something the user copied while
    // waiting for the room address. Check again while holding the clipboard.
    if(expectedSequence && GetClipboardSequenceNumber()!=expectedSequence){
        CloseClipboard();return false;
    }
    bool ok=false;
    auto memory=GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,(std::strlen(code)+1)*sizeof(wchar_t));
    if(memory){
        if(auto dest=static_cast<wchar_t*>(GlobalLock(memory))){
            for(unsigned i=0;code[i];++i)dest[i]=wchar_t(code[i]);
            GlobalUnlock(memory);
            if(EmptyClipboard()){
                bool local=true;
                for(auto name:{L"CanIncludeInClipboardHistory",L"CanUploadToCloudClipboard"}){
                    auto policy=GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,sizeof(DWORD));
                    auto format=RegisterClipboardFormatW(name);
                    if(!policy || !format || !SetClipboardData(format,policy)){
                        if(policy)GlobalFree(policy);
                        local=false;break;
                    }
                }
                ok=local && SetClipboardData(CF_UNICODETEXT,memory)!=nullptr;
            }
        }
        if(!ok){
            if(auto data=GlobalLock(memory)){
                SecureZeroMemory(data,GlobalSize(memory));GlobalUnlock(memory);
            }
            GlobalFree(memory);
        }
    }
    CloseClipboard();
    return ok;
}
bool copyRoom(unsigned expectedSequence){return copyLink(roomCode(),expectedSequence);}
bool copy(){
    const bool ok=copyLink(visibleCode());
    if(ok && phase()==Phase::Receipt)receiptSent();
    return ok;
}
// Accept a single invitation, optionally preceded by a copied chat timestamp
// and sender. Only remove layout characters. Never guess a payload character.
static bool readClipboardLink(const wchar_t *text,size_t capacity,char (&code)[maxCode]){
    constexpr size_t bound=2*maxCode;
    if(!text || !capacity)return reject(LinkIssue::Clipboard);
    const auto limit=(std::min)(capacity,bound);
    const auto size=wcsnlen_s(text,limit);
    if(!size)return reject(LinkIssue::Clipboard);
    if(size==limit)return reject(LinkIssue::Invalid);
    wchar_t plain[bound]{};Wipe erase{plain,sizeof plain};
    size_t count=0;
    for(size_t i=0;i<size;++i){
        wchar_t c=text[i];
        if(c==0xfeff || c==0x200b || c==0x200e || c==0x200f || c==0x2060 || c==0x061c ||
           (c>=0x2066 && c<=0x2069))continue;
        if(c>=0x202a && c<=0x202e)return reject(LinkIssue::Invalid);
        if(c==0x00a0 || c==0x202f || c==0x2028 || c==0x2029 || (c>=0x2000 && c<=0x200a))c=L' ';
        plain[count++]=c;
    }
    const auto *scheme=std::wcsstr(plain,L"://");
    if(!scheme)return reject(LinkIssue::Invalid);
    constexpr size_t width=sizeof(NexoVersion::scheme)-4;
    if(size_t(scheme-plain)<width || std::wcsncmp(scheme-width,NexoVersion::wideScheme,width)){
        if(std::wcsstr(plain,L"nexo://") || std::wcsstr(plain,L"nexo-bo1-"))return reject(LinkIssue::Version);
        return reject(LinkIssue::Invalid);
    }
    if(std::wcsstr(scheme+3,L"://"))return reject(LinkIssue::Multiple);
    auto layout=[](wchar_t c){return c==L' ' || c==L'\r' || c==L'\n' || c==L'\t';};
    auto first=scheme-width;
    auto end=static_cast<const wchar_t*>(plain)+count;
    while(end>first && layout(end[-1]))--end;
    auto before=first;
    while(before>plain && layout(before[-1]))--before;
    if(before>plain && (before[-1]==L'<' || before[-1]==96)){
        if(end<=first || end[-1]!=(before[-1]==L'<'?L'>':96))return reject(LinkIssue::Invalid);
        --before;--end;
        while(before>plain && layout(before[-1]))--before;
    }
    if(before!=plain){
        // A timestamped WhatsApp export, e.g. [11:30, 22/12/26] Sender: ...
        if(before-plain>192 || before[-1]!=L':')return reject(LinkIssue::Invalid);
        const wchar_t *stamp=plain;
        while(stamp<before && layout(*stamp))++stamp;
        if(stamp>=before || (*stamp!=L'[' && (*stamp<L'0'||*stamp>L'9')) ||
           !std::wmemchr(stamp,L':',before-stamp-1) ||
           (!std::wmemchr(stamp,L']',before-stamp) && !std::wmemchr(stamp,L'-',before-stamp)))
            return reject(LinkIssue::Invalid);
    }
    size_t n=0;
    for(auto cur=first;cur<end;++cur){
        if(layout(*cur))continue;
        if(*cur>127 || n+1>=maxCode)return reject(LinkIssue::Invalid);
        code[n++]=char(*cur);
    }
    code[n]=0;
    lastIssue=LinkIssue::None;
    return true;
}
#ifdef NEXO_TEST_KEY
bool testOtherRecipient(const char *text,char (&out)[maxCode]){
    Invitation other{};
    DWORD length=sizeof other;
    if(!parseLink(text,"join",&other,length) || length!=sizeof other)return false;
    other.tag[0]^=1;
    return linkText("join",&other,sizeof other,out);
}
bool testClipboard(const wchar_t *text,size_t length,char (&code)[maxCode]){
    return readClipboardLink(text,length,code);
}
#endif
static bool pasteLink(bool asHost,bool stun,bool shared,int guestCapacity=-1){
    lastIssue=LinkIssue::Clipboard;
    if(!OpenClipboard(nullptr))return false;
    char code[maxCode]{};
    Wipe wipe{code,sizeof code};
    bool valid=false;
    if(auto h=GetClipboardData(CF_UNICODETEXT)){
        const auto size=GlobalSize(h)/sizeof(wchar_t);
        if(auto text=static_cast<const wchar_t*>(GlobalLock(h))){
            valid=readClipboardLink(text,size,code);
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    if(guestCapacity>=0)return valid && contactGuest(code,guestCapacity);
    return valid && (shared?joinRoom(code,stun):importCode(asHost,stun,code));
}
bool pasteGuestLink(int capacity){return capacity>0?pasteLink(true,false,false,capacity):reject(LinkIssue::Capacity);}
bool pasteRoom(bool stun){return pasteLink(false,stun,true);}
bool paste(bool asHost,bool stun){return pasteLink(asHost,stun,false);
}
static bool normalize(const char *text,char (&code)[maxCode]){
    lastIssue=LinkIssue::Invalid;
    if(!text)return false;
    // Messaging applications can wrap long URLs across lines or enclose one
    // link in <...> or backticks. Never extract arbitrary text or multiple URLs.
    size_t n=0;
    for(size_t i=0;i<maxCode;++i){
        if(!text[i])break;
        if(i+1==maxCode)return false;
        if(std::strchr(" \t\r\n",text[i]))continue;
        code[n++]=text[i];
    }
    if(n>2 && ((code[0]=='<' && code[n-1]=='>') || (code[0]=='`' && code[n-1]=='`'))){
        std::memmove(code,code+1,n-2);n-=2;code[n]=0;
    }
    constexpr size_t width=sizeof(NexoVersion::scheme)-1;
    code[n]=0;
    const auto *scheme=std::strstr(code,"://");
    if(!scheme)return reject(LinkIssue::Invalid);
    if(std::strstr(scheme+3,"://"))return reject(LinkIssue::Multiple);
    if(std::strncmp(code,NexoVersion::scheme,width)){
        const bool version=!std::strncmp(code,"nexo://",7) || !std::strncmp(code,"nexo-bo1-",9);
        return reject(version?LinkIssue::Version:LinkIssue::Invalid);
    }
    return true;
}
bool joinRoom(const char *text,bool stun){
    char code[maxCode]{};
    Wipe wipe{code,sizeof code};
    if(!normalize(text,code))return false;
    return connectSharedRoom(code,stun);
}
bool retryRoomRoute(unsigned remainingMs){
    if(!remainingMs || remainingMs>roomRetryWindowMs || !sharedGuest() || active() ||
       !pending || !exchange || !exchange->sharedCode[0])return false;
    char code[maxCode]{};
    Wipe wipe{code,sizeof code};
    strcpy_s(code,exchange->sharedCode);
    const bool stun=pending->bootstrap || pending->stun || pending->relayOnly;
    // Destroy the old agent (including callbacks) before using fresh ICE
    // credentials. The host still checks the original invitation and expiry.
    cancel();
    if(!connectSharedRoom(code,stun))return false;
    pending->checkLimit=remainingMs;
    return true;
}
bool importCode(bool asHost,bool stun,const char *text){
    if(pending && pending->hosting!=asHost)return false;
    char code[maxCode]{};
    Wipe wipe{code,sizeof code};
    if(!normalize(text,code))return false;
    if(!pending)return asHost && begin(true,stun,code);
    return connect(code);
}
}
