#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <bcrypt.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <new>
#include "bo1_secure.h"
#include "bo1_return.h"
#include "bo1_lan.h"
#include "bo1_dtls.h"
#include "bo1_p2p.h"

#pragma comment(lib,"bcrypt.lib")
extern SOCKET ip_socket;

namespace NexoLan {
namespace {
using Bytes=unsigned char;
using Key=std::array<Bytes,32>;
using Salt=std::array<Bytes,16>;
constexpr size_t maxPassword=1024*1024, maxPlain=16384, maxHandshake=1472;
constexpr unsigned offerTimeout=6000, handshakeTimeout=15000, idleTimeout=120000;
constexpr unsigned maxPending=6, maxPeers=limit(false)+maxPending;
constexpr unsigned cookiePeriod=30000;
// A legacy client consumes T5P1 controls without interpreting them as game
// traffic. All discovery messages have the same size, even on open hosts.
// 0 magic, 8 MP/ZM, 9 type, 10 requires password, 11 reserved, 12 IP,
// 16 port, 20 client nonce, 36 session salt, 52 reserved (zero),
// 84 issue time, 88 endpoint cookie. Application data uses DTLS directly.
using Hello=std::array<Bytes,120>;
enum : Bytes { Query=1, Offer=2, Confirm=3 };
bool randomBytes(Bytes *dest,ULONG size){
    return BCryptGenRandom(nullptr,dest,size,BCRYPT_USE_SYSTEM_PREFERRED_RNG)>=0;
}
bool equalBytes(const Bytes *a,const Bytes *b,size_t n){
    volatile unsigned diff=0;
    for(size_t i=0;i<n;++i)diff=diff|(a[i]^b[i]);
    return diff==0;
}
bool emptyBytes(const Bytes *p,size_t n){
    for(size_t i=0;i<n;++i)if(p[i])return false;
    return true;
}
bool rawSend(Endpoint dest,const Bytes *p,size_t n){
    if(!ip_socket || ip_socket==INVALID_SOCKET || !n || n>maxPlain+37)return false;
    if(virtualPeer(dest.ip))return Ice::send(dest,p,n);
    sockaddr_in addr{};
    addr.sin_family=AF_INET;
    addr.sin_port=htons(static_cast<unsigned short>(dest.port));
    addr.sin_addr.s_addr=htonl(dest.ip);
    return sendto(ip_socket,reinterpret_cast<const char*>(p),int(n),0,
        reinterpret_cast<sockaddr*>(&addr),sizeof addr)==int(n);
}
void packPeer(Endpoint ep,Bytes *out){
    putRoomInt(out,ep.ip);
    out[4]=Bytes(ep.port>>8);out[5]=Bytes(ep.port);
}
struct Sha256 {
    BCRYPT_ALG_HANDLE alg=nullptr;
    explicit Sha256(ULONG flags=BCRYPT_ALG_HANDLE_HMAC_FLAG){
        if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,flags)<0)
            alg=nullptr;
    }
    ~Sha256(){if(alg)BCryptCloseAlgorithmProvider(alg,0);}
};
struct Derivation {
    std::unique_ptr<Bytes[]> input;
    ULONG length=0;
    Salt salt{};
    Key key{};
    std::atomic<bool> done{false};
    bool ok=false;
    void wipe(){
        if(input){SecureZeroMemory(input.get(),length);input.reset();}
    }
    ~Derivation(){wipe();SecureZeroMemory(key.data(),key.size());}
};
std::atomic<int> deriving{0},workers{0};
bool hashLongPassword(Bytes *input,ULONG length,Key &output){
    // RFC 2104, section 2. Normalize an HMAC-SHA256 key longer than one
    // block once, rather than making the provider rehash it each round.
    Sha256 sha(0);
    BCRYPT_HASH_HANDLE h=nullptr;
    if(!sha.alg || BCryptCreateHash(sha.alg,&h,nullptr,0,nullptr,0,0)<0)return false;
    const bool ok=BCryptHashData(h,input,length,0)>=0 &&
                  BCryptFinishHash(h,output.data(),ULONG(output.size()),0)>=0;
    BCryptDestroyHash(h);
    return ok;
}
void CALLBACK deriveKey(PTP_CALLBACK_INSTANCE,void *arg){
    std::unique_ptr<std::shared_ptr<Derivation>> owner(static_cast<std::shared_ptr<Derivation>*>(arg));
    auto &job=**owner;
    Sha256 sha;
    Key normalized{};
    const bool longKey=job.length>64;
    job.ok=sha.alg && (!longKey || hashLongPassword(job.input.get(),job.length,normalized)) &&
        BCryptDeriveKeyPBKDF2(sha.alg,longKey?normalized.data():job.input.get(),
        longKey?ULONG(normalized.size()):job.length,
        job.salt.data(),ULONG(job.salt.size()),600000,job.key.data(),ULONG(job.key.size()),0)>=0;
    SecureZeroMemory(normalized.data(),normalized.size());
    job.wipe();
    job.done.store(true,std::memory_order_release);
    --deriving;
}
struct Flight {
    Bytes data[maxHandshake];
    size_t length=0;
};

// QA reads only counters and negotiated parameters. Never retain plaintext,
// wire payloads, credentials, IPs or player names. The session label hashes
// the public discovery challenge solely to pair two independent log files.
bool auditEnabled(){
    static const bool enabled=[]{
        const auto *qa=std::getenv("BO1_N4_QA"), *dtls=std::getenv("NEXO_QA_DTLS");
        return qa && dtls && !std::strcmp(qa,"1") && !std::strcmp(dtls,"1");
    }();
    return enabled;
}
struct Direction {
    unsigned long long game=0,room=0,control=0,bytes=0,records=0,wire=0,bad=0;
    size_t peak=0,wirePeak=0;
    void payload(const Bytes *p,size_t n){
        if(roomHeader(p,n,zombies))++room;
        else if(n<4 || getRoomInt(p)==0xffffffffu)++control;
        else ++game;
        bytes+=n;
        peak=(std::max)(peak,n);
    }
    void record(const Bytes *p,size_t n,size_t decoded=0){
        // Count only application records. Handshake retries and alerts are
        // separate DTLS messages, never engine packets.
        if(!decoded && n>=13 && p[0]>=20 && p[0]<23 && p[1]==0xfe)return;
        if(n<=37 || n>maxPlain+37 || p[0]!=23 || p[1]!=0xfe || p[2]!=0xfd ||
           !(p[3] || p[4]) || size_t(p[11])*256+p[12]!=n-13 ||
           (decoded && decoded+37!=n))++bad;
        ++records;
        wire+=n;
        wirePeak=(std::max)(wirePeak,n);
    }
    void print(FILE *f,const char *side) const{
        std::fprintf(f," %s_game=%llu %s_room=%llu %s_control=%llu %s_bytes=%llu %s_peak=%zu"
            " %s_records=%llu %s_wire=%llu %s_wirepeak=%zu %s_bad=%llu",
            side,game,side,room,side,control,side,bytes,side,peak,
            side,records,side,wire,side,wirePeak,side,bad);
    }
};
struct Audit {
    Direction tx,rx;
    DWORD last=0;
    char id[25]{};
    bool host=false,locked=false;
    Dtls::Negotiated info{};
    bool begin(const Dtls &tls,const Bytes *challenge,bool server,bool password){
        Bytes digest[32]{};
        Sha256 sha(0);
        BCRYPT_HASH_HANDLE hash=nullptr;
        if(!tls.negotiated(info) || !sha.alg ||
           BCryptCreateHash(sha.alg,&hash,nullptr,0,nullptr,0,0)<0)return false;
        const bool ok=BCryptHashData(hash,const_cast<Bytes*>(challenge),16,0)>=0 &&
                      BCryptFinishHash(hash,digest,sizeof digest,0)>=0;
        BCryptDestroyHash(hash);
        if(!ok)return false;
        constexpr char hex[]="0123456789abcdef";
        for(size_t i=0;i<12;++i){
            id[i*2]=hex[digest[i]>>4];
            id[i*2+1]=hex[digest[i]&15];
        }
        host=server;locked=password;
        log("open");
        return true;
    }
    // Called under the transport lock, never on the TLS worker or per packet.
    void log(const char *event){
        static bool created=false;
        const auto pid=GetCurrentProcessId();
        last=GetTickCount();
        char file[64];
        std::snprintf(file,sizeof file,"dtls-%lu.log",pid);
        FILE *f=nullptr;
        if(fopen_s(&f,file,created?"ab":"wb") || !f)return;
        created=true;
        std::fprintf(f,"v=2 event=%s pid=%lu id=%s role=%s mode=%s access=%s"
            " mbed=%s psa=%s pake=JPAKE-P256-SHA256 protocol=%s suite=%s code=%d overhead=%d in=%d out=%d",
            event,pid,id,host?"host":"client",zombies?"zm":"mp",locked?"clave":"abierto",
            info.library,info.crypto,info.protocol,info.suite,info.suiteId,info.expansion,info.maxIn,info.maxOut);
        tx.print(f,"tx");rx.print(f,"rx");
        std::fputc('\n',f);
        std::fclose(f);
    }
};
struct Peer {
    Endpoint remote{};
    bool server=false,direct=false,started=false,failed=false;
    DWORD created=0,seen=0,lastStep=0;
    Salt nonce{};
    Bytes binding[Dtls::bindingSize]{};
    Key key{};
    std::unique_ptr<Dtls> tls;
    std::unique_ptr<Audit> audit;
    // The worker owns TLS and output until busy transitions back to false.
    // Socket access stays on engine threads even when a session is cancelled.
    std::atomic<bool> busy{false};
    Flight in[8],out[8],work;
    int nIn=0,nOut=0;
    ~Peer(){SecureZeroMemory(key.data(),key.size());}
};
bool emit(void *opaque,const Bytes *p,size_t n){
    auto &peer=*static_cast<Peer*>(opaque);
    if(peer.direct){
        const bool sent=rawSend(peer.remote,p,n);
        if(sent && peer.audit)peer.audit->tx.record(p,n);
        return sent;
    }
    if(!p || !n || n>maxHandshake || peer.nOut>=8)return false;
    auto &packet=peer.out[peer.nOut++];
    std::memcpy(packet.data,p,n);
    packet.length=n;
    return true;
}
void CALLBACK handshake(PTP_CALLBACK_INSTANCE,void *arg){
    std::unique_ptr<std::shared_ptr<Peer>> owner(static_cast<std::shared_ptr<Peer>*>(arg));
    auto &p=**owner;
    if(!p.started){
        Bytes id[6]{};
        packPeer(p.remote,id);
        p.tls.reset(new(std::nothrow) Dtls());
        p.failed=!p.tls || !p.tls->init(p.server,p.key.data(),id,emit,&p,p.binding);
        SecureZeroMemory(p.key.data(),p.key.size());
        p.started=true;
    }
    if(!p.failed){
        const int rc=p.tls->step(p.work.length?p.work.data:nullptr,p.work.length,nullptr,0);
        p.failed=rc<0 || p.tls->failed();
    }
    p.busy.store(false,std::memory_order_release);
    --workers;
}
std::mutex guard;
std::atomic<SecureState> state{SecureState::Off};
std::atomic<const char*> reason{""};
bool server=false,protectedHost=false;
Endpoint target{};
Salt salt{};
Key key{},cookieSecret{};
std::shared_ptr<Derivation> job;
std::array<std::shared_ptr<Peer>,maxPeers> peers;
Hello query{},confirmation{};
char selectedLabel[25]{};
// The multicast browser needs a label, never the player's name. The label
// is public and cannot authenticate a host. Only Finished admits the peer.
void labelFor(char (&label)[25],bool locked,const Bytes *sessionSalt){
    std::memset(label,0,sizeof label);
    std::snprintf(label,sizeof label,"%s %02X%02X%02X%02X",locked?"KEY":"LAN",
                  unsigned(sessionSalt[0]),unsigned(sessionSalt[1]),unsigned(sessionSalt[2]),unsigned(sessionSalt[3]));
}
void openSeed(){
    // A public PAKE input for an intentionally unauthenticated room. No
    // traffic key or PSK is advertised. Each pair runs a fresh exchange.
    static constexpr char domain[]="Nexo BO1 Open 2";
    key={};
    std::memcpy(key.data(),domain,sizeof domain);
    std::memcpy(key.data()+16,salt.data(),salt.size());
}
DWORD since=0,lastHello=0,lastOffer=0,lastTick=0,budgetAt=0;
unsigned budget=0;
void releasePeer(std::shared_ptr<Peer> &slot){
    if(slot && slot->audit)slot->audit->log(slot->failed?"failed":"close");
    slot.reset();
}
void clearSession(){
    job.reset();
    for(auto &p:peers)releasePeer(p);
    SecureZeroMemory(key.data(),key.size());
    SecureZeroMemory(cookieSecret.data(),cookieSecret.size());
    SecureZeroMemory(confirmation.data(),confirmation.size());
    selectedLabel[0]=0;
    salt={};query={};server=protectedHost=false;target={};
    budgetAt=lastTick=lastHello=lastOffer=since=0;
    budget=0;
}
bool fail(const char *why){
    clearSession();
    reason.store(why);
    state.store(SecureState::Failed);
    return false;
}
bool derive(const char *password){
    if(!password || !*password)return false;
    const size_t n=strnlen_s(password,maxPassword+1);
    if(n>maxPassword)return fail("Password exceeds the 1 MiB limit.");
    // Repeated cancellation cannot accumulate unbounded background work.
    if(deriving.load()>=2)return fail("Please wait and try again.");
    job=std::make_shared<Derivation>();
    job->input.reset(new(std::nothrow) Bytes[n]);
    if(!job->input)return fail("Unable to reserve password memory.");
    std::memcpy(job->input.get(),password,n);
    job->length=ULONG(n);job->salt=salt;
    auto *task=new(std::nothrow) std::shared_ptr<Derivation>(job);
    ++deriving;
    if(!task || !TrySubmitThreadpoolCallback(deriveKey,task,nullptr)){
        delete task;--deriving;
        return fail("Unable to start password verification.");
    }
    state.store(SecureState::Deriving);
    since=GetTickCount();
    return true;
}
bool makeCookie(const Hello &offer,Endpoint source,Key &out){
    // Bind the complete offer and source address to this activation. Do
    // not allocate a peer or submit a key exchange before the echo returns.
    static Sha256 sha;
    if(!sha.alg)return false;
    BCRYPT_HASH_HANDLE h=nullptr;
    if(BCryptCreateHash(sha.alg,&h,nullptr,0,cookieSecret.data(),ULONG(cookieSecret.size()),0)<0)return false;
    Bytes input[94];
    std::memcpy(input,offer.data(),88);
    input[9]=Offer;
    packPeer(source,input+88);
    const bool ok=BCryptHashData(h,input,sizeof input,0)>=0 &&
        BCryptFinishHash(h,out.data(),ULONG(out.size()),0)>=0;
    BCryptDestroyHash(h);
    return ok;
}
std::shared_ptr<Peer> *lookup(Endpoint remote){
    for(auto &p:peers)if(p && p->remote==remote)return &p;
    return nullptr;
}
bool createPeer(Endpoint remote,DWORD now,const Hello &offer){
    unsigned count=0,pending=0;
    std::shared_ptr<Peer> *empty=nullptr;
    for(auto &p:peers){
        if(!p){if(!empty)empty=&p;continue;}
        if(p->remote==remote)return true;
        count++;
        if(!p->direct)pending++;
    }
    if(!empty || count>=unsigned(seats)+maxPending || pending>=maxPending)return false;
    auto p=std::make_shared<Peer>();
    p->remote=remote;p->server=server;p->key=key;
    if(virtualPeer(remote.ip) && !Ice::bindKey(remote,p->key.data(),p->key.size()))return false;
    std::memcpy(p->binding,offer.data(),sizeof p->binding);
    std::memcpy(p->nonce.data(),offer.data()+20,p->nonce.size());
    p->created=p->seen=now;p->lastStep=now-50;
    *empty=std::move(p);
    return true;
}
void beginHandshake(DWORD now){
    if(!createPeer(target,now,confirmation)){fail("Unable to start secure connection.");return;}
    SecureZeroMemory(key.data(),key.size());
    state.store(SecureState::Handshake);
    since=now;
    rawSend(target,confirmation.data(),confirmation.size());
}
void serverControl(Endpoint source,Hello &msg,DWORD now){
    if(state.load()!=SecureState::Ready || !hosting())return;
    const Endpoint localPeer{getRoomInt(msg.data()+12),getRoomInt(msg.data()+16)};
    if(!localPeer.port || localPeer.port>65535 || !secureLocalTarget(localPeer,source))return;
    // Hard ceiling on work and replies, including invalid cookie echoes.
    if(now-budgetAt>=1000){budgetAt=now;budget=0;}
    if(budget>=64)return;
    ++budget;
    sockaddr_in addr{};int len=sizeof addr;
    if(virtualPeer(source.ip)){
        if(localPeer.port!=Ice::host.port)return;
    }else if(getsockname(ip_socket,reinterpret_cast<sockaddr*>(&addr),&len) ||
             ntohs(addr.sin_port)!=localPeer.port)return;
    Key mac{};
    if(msg[9]==Query){
        if(msg[10] || !emptyBytes(msg.data()+36,msg.size()-36))return;
        msg[9]=Offer;
        msg[10]=protectedHost?1:0;
        std::memcpy(msg.data()+36,salt.data(),salt.size());
        putRoomInt(msg.data()+84,now);
        if(!makeCookie(msg,source,mac))return;
        std::memcpy(msg.data()+88,mac.data(),mac.size());
        rawSend(source,msg.data(),msg.size());
    }else if(msg[9]==Confirm){
        if(now-getRoomInt(msg.data()+84)>cookiePeriod ||
           !makeCookie(msg,source,mac) || !equalBytes(mac.data(),msg.data()+88,mac.size()))return;
        auto *prior=lookup(source);
        if(prior){
            // A second unauthenticated hello cannot evict a live private route.
            if(virtualPeer(source.ip) && (*prior)->direct)return;
            if(equalBytes((*prior)->nonce.data(),msg.data()+20,16))return;
            // A new attempt from the same game port must not inherit an
            // old session. Ignore delayed echoes from an earlier attempt.
            if(int(getRoomInt(msg.data()+84)-(*prior)->created)<0)return;
            releasePeer(*prior);
        }
        createPeer(source,now,msg);
    }
}
void clientControl(Endpoint source,Hello &msg,DWORD now){
    const auto phase=state.load();
    if(!(target==source) || msg[9]!=Offer || msg[10]>1 ||
       (phase!=SecureState::Discovering && phase!=SecureState::Password && phase!=SecureState::Deriving) ||
       !equalBytes(msg.data()+12,query.data()+12,24))return;
    const bool password=msg[10]!=0;
    if(!emptyBytes(msg.data()+52,key.size()))return;
    if(selectedLabel[0]){
        char received[25]{};
        labelFor(received,password,msg.data()+36);
        if(std::strcmp(selectedLabel,received))return;
    }
    if(phase!=SecureState::Discovering && (!password || !equalBytes(salt.data(),msg.data()+36,salt.size())))return;
    lastOffer=now;
    confirmation=msg;
    confirmation[9]=Confirm;
    if(phase!=SecureState::Discovering)return;
    std::memcpy(salt.data(),msg.data()+36,salt.size());
    protectedHost=password;
    if(password)state.store(SecureState::Password);
    else{
        openSeed();
        beginHandshake(now);
    }
}
void progress(std::shared_ptr<Peer> &slot,DWORD now){
    auto &p=*slot;
    if(p.direct){
        if(!server && virtualPeer(p.remote.ip) && Ice::count()!=1){
            fail("Peer connection lost. Exchange a new code.");return;
        }
        if(now-p.seen>idleTimeout || p.failed){
            if(server){Ice::retire(p.remote);releasePeer(slot);}else fail("Secure connection lost.");
        }else if(now-p.lastStep>=25){
            p.lastStep=now;
            p.failed=p.tls->step(nullptr,0,nullptr,0)<0;
            if(p.audit && now-p.audit->last>=3000)p.audit->log("sample");
        }
        if(slot && virtualPeer(p.remote.ip) && !p.failed){
            Ice::servicePaths(p.remote,*p.tls);
            p.failed=p.tls->failed();
        }
        return;
    }
    if(now-p.created>=(!server && Ice::sharedGuest()?Ice::roomCheckMs:handshakeTimeout)){
        if(server)slot.reset();
        else fail(protectedHost?"Check the password or network connection.":"Secure connection timed out.");
        return;
    }
    if(p.busy.load(std::memory_order_acquire))return;
    if(p.failed){
        if(server)slot.reset();
        else fail(protectedHost?"Check the password or network connection.":"Unable to establish secure connection.");
        return;
    }
    if(p.nOut && !p.server && !(p.tls && p.tls->ready()))
        rawSend(p.remote,confirmation.data(),confirmation.size());
    for(int i=0;i<p.nOut;++i)rawSend(p.remote,p.out[i].data,p.out[i].length);
    p.nOut=0;
    if(p.tls && p.tls->ready()){
        p.direct=true;p.seen=now;
        if(virtualPeer(p.remote.ip))Ice::established(p.remote);
        if(auditEnabled()){
            p.audit.reset(new(std::nothrow) Audit());
            if(p.audit && !p.audit->begin(*p.tls,server?p.nonce.data():query.data()+20,server,protectedHost))
                p.audit.reset();
        }
        if(!server){
            SecureZeroMemory(confirmation.data(),confirmation.size());
            state.store(SecureState::Ready);
        }
        return;
    }
    if(!p.nIn && ((!p.started && p.server) || now-p.lastStep<50))return;
    if(workers.load()>=2)return;
    auto *task=new(std::nothrow) std::shared_ptr<Peer>(slot);
    if(!task){p.failed=true;return;}
    p.work.length=0;
    if(p.nIn){
        p.work=p.in[0];
        --p.nIn;
        for(int i=0;i<p.nIn;++i)p.in[i]=p.in[i+1];
    }
    p.lastStep=now;p.busy.store(true,std::memory_order_release);++workers;
    if(!TrySubmitThreadpoolCallback(handshake,task,nullptr)){
        delete task;--workers;p.busy.store(false);p.failed=true;
    }
}
}

SecureState secureState(){return state.load();}
const char *secureError(){return reason.load();}
bool secureActive(){return secureState()!=SecureState::Off || hosting() || gameTransportOwned();}
bool secureReady(Endpoint remote){
    std::lock_guard<std::mutex> lock(guard);
    auto *p=lookup(remote);
    return secureState()==SecureState::Ready && p && (*p)->direct && !(*p)->failed;
}
void secureStop(bool keepRoute){
    std::lock_guard<std::mutex> lock(guard);
    if(!keepRoute)Ice::reset();
    clearSession();
    reason.store("");
    state.store(SecureState::Off);
}
bool secureHost(const char *password){
    std::lock_guard<std::mutex> lock(guard);
    state.store(SecureState::Deriving);
    clearSession();
    reason.store("");
    if(!Dtls::initialize())return fail("LAN encryption unavailable.");
    server=true;
    protectedHost=password && *password;
    if(!randomBytes(salt.data(),ULONG(salt.size())) ||
       !randomBytes(cookieSecret.data(),ULONG(cookieSecret.size())))
        return fail("Unable to initialize session.");
    if(protectedHost)return derive(password);
    openSeed();
    state.store(SecureState::Ready);
    return true;
}
bool secureLabel(char (&label)[25]){
    std::lock_guard<std::mutex> lock(guard);
    if(!server || state.load()!=SecureState::Ready)return false;
    labelFor(label,protectedHost,salt.data());
    return true;
}
bool secureBegin(Endpoint peer,const char *expectedLabel){
    std::lock_guard<std::mutex> lock(guard);
    if(hosting())return false;
    state.store(SecureState::Discovering);
    clearSession();
    reason.store("");
    if(!Dtls::initialize())return fail("LAN encryption unavailable.");
    if(!peer.port || peer.port>65535 || !nearby(peer.ip))return fail("Host is outside this network.");
    if(expectedLabel){
        if(!validName(expectedLabel))return fail("Invalid LAN session.");
        strcpy_s(selectedLabel,expectedLabel);
    }
    target=peer;
    std::memcpy(query.data(),"T5P1NXD2",8);
    query[8]=Bytes(seats);query[9]=Query;
    putRoomInt(query.data()+12,peer.ip);
    putRoomInt(query.data()+16,peer.port);
    if(!randomBytes(query.data()+20,16))return fail("Unable to initialize session.");
    since=lastHello=GetTickCount();
    rawSend(target,query.data(),query.size());
    return true;
}
bool secureSubmit(const char *password){
    std::lock_guard<std::mutex> lock(guard);
    if(server || state.load()!=SecureState::Password)return false;
    return derive(password);
}
void secureTick(){
    if(secureState()==SecureState::Off)return;
    std::lock_guard<std::mutex> lock(guard);
    const DWORD now=GetTickCount();
    if(now==lastTick)return;
    lastTick=now;
    const auto phase=state.load();
    if(phase==SecureState::Failed || phase==SecureState::Off || phase==SecureState::Ended)return;
    if(!server && !nearby(target.ip)){fail("Host is outside this network.");return;}
    if(phase==SecureState::Discovering){
        if(virtualPeer(target.ip) && Ice::count()!=1){fail("Peer connection lost. Exchange a new code.");return;}
        const bool shared=Ice::sharedGuest();
        if(now-since>=(shared?Ice::roomJoinMaxMs:virtualPeer(target.ip)?300000u:offerTimeout)){
            fail(shared?"Room not responding.":virtualPeer(target.ip)?"Host has not started the match. Retry.":"No secure LAN response. Check host and version.");
            return;
        }
        // The first hello can race ICE admission. Retry promptly, then
        // back off so a full group cannot flood a host that is still loading.
        const unsigned interval=shared?(now-since<1500u?200u:now-since<8000u?400u:1000u):400u;
        if(now-lastHello>=interval){
            lastHello=now;
            rawSend(target,query.data(),query.size());
        }
        return;
    }
    if(phase==SecureState::Password || phase==SecureState::Deriving){
        // A player may spend minutes entering a passphrase. Renew the
        // return-address cookie without re-sending any password or key.
        const bool lobby=!server && Ice::sharedGuest();
        // Time out a missing host, never a player still typing a password.
        if(lobby && phase==SecureState::Password && now-lastOffer>=Ice::roomCheckMs){
            fail("Room not responding.");return;
        }
        if(!server && now-lastHello>=(lobby?3000u:10000u)){
            lastHello=now;
            rawSend(target,query.data(),query.size());
        }
        if(!job)return;
        if(!job->done.load(std::memory_order_acquire)){
            if(now-since>=30000)fail("Password verification timed out.");
            return;
        }
        if(!job->ok){fail("Unable to verify the password.");return;}
        key=job->key;job.reset();
        if(server)state.store(SecureState::Ready);
        else beginHandshake(now);
    }
    for(auto &p:peers)if(p){
        progress(p,now);
        if(state.load()==SecureState::Failed)break;
    }
}
bool secureSend(Endpoint to,const Bytes *data,size_t n){
    if(Lobby::waiting() && (!data || n!=RoomPacket{}.size() || !roomHeader(data,int(n),zombies)))return false;
    if(!data || !n || n>maxPlain || secureState()!=SecureState::Ready || !nearby(to.ip))return false;
    std::lock_guard<std::mutex> lock(guard);
    auto *found=lookup(to);
    if(!found || !(*found)->direct)return false;
    auto &p=**found;
    if(p.failed)return false;
    const bool ok=p.tls->write(data,n);
    if(ok && p.audit)p.audit->tx.payload(data,n);
    p.failed=p.tls->failed();
    return ok;
}
int secureReceive(Endpoint from,Bytes *data,int length,int capacity){
    if(!data || length<=0 || length>capacity)return 0;
    const bool meta=length==int(Hello{}.size()) && !std::memcmp(data,"T5P1NXD2",8);
    const bool exchange=Dtls::isExchange(data,size_t(length));
    const bool record=length>=13 && data[0]>=20 && data[0]<=23 &&
        data[1]==0xfe && (data[2]==0xfd || data[2]==0xff);
    if(!secureActive()){
        if(virtualPeer(from.ip))return 0;
        // Discard late handshakes and room queries after leaving a session.
        if(meta || exchange || record || (length>=7 && !std::memcmp(data,"T5P1NXD",7)) || (length==int(RoomPacket{}.size()) && !std::memcmp(data,"T5P1NXLR",8)))return 0;
        return length;
    }
    if((!record && !exchange && !meta) || size_t(length)>maxPlain+37 || !from.port ||
       from.port>65535 || !nearby(from.ip))return 0;
    std::lock_guard<std::mutex> lock(guard);
    const DWORD now=GetTickCount();
    if(meta){
        // An independent room may admit known ICE routes before a map exists.
        if(Lobby::waiting() && !(Lobby::host() && Ice::sharedHost() && Ice::live(from.ip)))return 0;
        if(data[8]!=seats || data[11])return 0;
        Hello msg;
        std::memcpy(msg.data(),data,msg.size());
        if(server)serverControl(from,msg,now);
        else clientControl(from,msg,now);
        return 0;
    }
    auto *found=lookup(from);
    if(!found)return 0;
    auto &p=**found;
    if(!p.direct){
        if(length<=int(maxHandshake) && p.nIn<8){
            auto &flight=p.in[p.nIn++];
            flight.length=size_t(length);
            std::memcpy(flight.data,data,flight.length);
        }
        return 0;
    }
    if(p.failed || exchange)return 0;
    // Each TLS object has one owner at a time. The fast path never queues
    // gameplay packets onto worker threads, and never returns wire bytes.
    thread_local Bytes plain[maxPlain];
    const int n=p.tls->step(data,size_t(length),plain,(std::min)(maxPlain,size_t(capacity)));
    if(n<0 || p.tls->failed()){p.failed=true;return 0;}
    if(n<=0 || n>capacity || size_t(n)>maxPlain)return 0;
    if(virtualPeer(from.ip)){
        const auto delivery=Ice::verifiedRecord(from,data,unsigned(length),plain,unsigned(n),*p.tls);
        if(delivery!=Ice::Delivery::Payload){
            if(delivery==Ice::Delivery::Heartbeat)p.seen=now;
            SecureZeroMemory(plain,size_t(n));return 0;
        }
    }
    // Voluntary departure releases just this guest, even if their link
    // is still valid. Only accept this on a verified lobby channel.
    if(server && Lobby::host() && Ice::sharedHost() && roomHeader(plain,n,zombies) &&
       plain[10]==Bytes(RoomType::Left)){
        const auto left=roomMessage(RoomType::Left,1,zombies);
        if(!std::memcmp(left.data(),plain,left.size()))p.failed=true;
        SecureZeroMemory(plain,size_t(n));return 0;
    }
    // Only the authenticated host of this DTLS session can end it.
    // RoomType::Closed means late joining is disabled, not a lost lobby.
    if(!server && Ice::sharedGuest() && from==Ice::host && roomHeader(plain,n,zombies) &&
       plain[10]==Bytes(RoomType::Ended)){
        const auto end=roomMessage(RoomType::Ended,1,zombies);
        if(!gameTransportOwned() && !std::memcmp(end.data(),plain,end.size()))
            state.store(SecureState::Ended);
        SecureZeroMemory(plain,size_t(n));return 0;
    }
    if(Lobby::waiting() && !roomHeader(plain,n,zombies)){
        SecureZeroMemory(plain,size_t(n));
        return 0;
    }
    if(p.audit){
        p.audit->rx.record(data,size_t(length),size_t(n));
        p.audit->rx.payload(plain,size_t(n));
    }
    p.seen=now;
    std::memcpy(data,plain,size_t(n));
    SecureZeroMemory(plain,size_t(n));
    return n;
}
}
