#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <bcrypt.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <new>
#include "bo1_secure.h"
#include "bo1_ingress.h"
#include "bo1_network_version.h"
#include "bo1_return.h"
#include "bo1_lan.h"
#include "bo1_dtls.h"
#include "bo1_p2p.h"
#ifndef KISAK_SP
#include "bo1_lan_cards_protocol.h"
#endif

#pragma comment(lib,"bcrypt.lib")
extern SOCKET ip_socket;

namespace NexoLan {
namespace {
using Bytes=unsigned char;
using Key=std::array<Bytes,32>;
using Salt=std::array<Bytes,16>;
constexpr size_t maxPassword=1024*1024, maxPlain=Dtls::maxPayload, maxHandshake=Dtls::handshakeMtu;
constexpr unsigned offerTimeout=6000, handshakeTimeout=15000, idleTimeout=120000;
constexpr unsigned maxPending=4, maxPeers=limit(false)+maxPending;
constexpr unsigned cookiePeriod=30000;
// A legacy client consumes T5P1 controls without interpreting them as game
// traffic. All discovery messages have the same size, even on open hosts.
// 0 magic, 8 MP/ZM, 9 type, 10 requires password, 11 reserved, 12 IP,
// 16 port, 20 client nonce, 36 session salt, 52 exact release, 56 Online proof (zero for LAN),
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
bool rawSend(Endpoint dest,const Bytes *p,size_t n,uint64_t generation){
    if(!ip_socket || ip_socket==INVALID_SOCKET || !n || n>Dtls::maxDatagram)return false;
    if(virtualPeer(dest.ip))return generation && Ice::send(dest,p,n,generation);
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
    const bool ready=sha.alg && (!longKey || hashLongPassword(job.input.get(),job.length,normalized));
    if(longKey)job.wipe();
    job.ok=ready &&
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
        if(!Dtls::isProtected(p,n) || (decoded && Dtls::wireSize(decoded)!=n))++bad;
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
    uint64_t generation=0;
    bool current()const{return !virtualPeer(remote.ip) ||
        (generation && Ice::generation(remote)==generation);}
    bool server=false,direct=false,started=false,failed=false;
    DWORD created=0,seen=0,lastStep=0;
    Salt nonce{};
    Bytes binding[Dtls::bindingSize]{};
    Key key{};
    std::unique_ptr<Dtls> tls;
    std::unique_ptr<Audit> audit;
#ifndef KISAK_SP
    Cards::Protocol::Channel cards{};
#endif
    // The worker owns TLS and output until busy transitions back to false.
    // Socket access stays on engine threads even when a session is cancelled.
    std::atomic<bool> busy{false};
    Ingress::PeerTraffic traffic;
    Flight in[8],out[8],work;
    int firstIn=0,nIn=0,nOut=0;
    ~Peer(){
        SecureZeroMemory(key.data(),key.size());
        SecureZeroMemory(binding,sizeof binding);
        SecureZeroMemory(nonce.data(),nonce.size());
    }
};
bool emit(void *opaque,const Bytes *p,size_t n){
    auto &peer=*static_cast<Peer*>(opaque);
    if(peer.direct){
        const bool sent=rawSend(peer.remote,p,n,peer.generation);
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
std::atomic<unsigned> seatLimit{seats-1};
std::atomic<SecureState> state{SecureState::Off};
std::atomic<const char*> reason{""};
bool server=false,protectedHost=false;
Endpoint target{};
uint64_t targetGeneration=0;
Salt salt{};
Key key{},cookieSecret{};
std::shared_ptr<Derivation> job;
std::array<std::shared_ptr<Peer>,maxPeers> peers;
#ifndef KISAK_SP
// All access, including UI copies, is serialized by the existing DTLS lock.
// Local profile publications survive a change of server. Remote data never does.
Cards::Protocol::Picture localCards[4]{};
Cards::Protocol::Catalog catalog{};
Cards::Protocol::Receiver receiver{};
uint32_t cardSerial=0,lastCardSend=0;
unsigned cardCursor=0;

void sendCards(uint32_t now){
    // One small record per interval across the whole host, round-robin.
    // Do not accumulate credit during stalls or map loading.
    if(!catalog.version || now-lastCardSend<16)return;
    for(unsigned i=0;i<maxPeers;++i){
        cardCursor=(cardCursor+1)%maxPeers;
        const auto &slot=peers[cardCursor];
        if(!slot || !slot->direct || slot->failed)continue;
        auto &p=*slot;
        RoomPacket packet;
        if(server){
            if(!p.cards.next(catalog,now,packet))continue;
        }else if((!Lobby::guest() && !gameTransportOwned()) ||
                 !receiver.next(catalog,localCards[0],now,packet))continue;
        if(p.tls->writeOptional(packet.data(),packet.size()) && p.audit)
            p.audit->tx.payload(packet.data(),packet.size());
        p.failed=p.tls->failed();
        lastCardSend=now;
        break;
    }
}
#endif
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
DWORD since=0,lastHello=0,lastOffer=0,lastTick=0;
Ingress::Handshakes admission;
// Confirm proves return reachability, not possession of a password. Park
// only the accepted public hello until its first matching exchange flight
// arrives. Never tie up a Peer, a key copy or one of the six negotiations
// on a confirmation alone. The guest repeats Confirm before each retry.
class Confirmations {
    struct Pending {
        Endpoint source{};
        uint64_t generation=0;
        DWORD received=0;
        Hello hello{};
    };
    struct Used {
        Endpoint source{};
        DWORD issued=0;
        Salt nonce{};
    };
    // Fixed storage. Admission permits a burst of 24 and 24 confirms/s.
    static constexpr unsigned waitMs=3000;
    std::array<Pending,24+24*waitMs/1000> pending{};
    std::array<Used,24+24*(cookiePeriod/1000+1)> used{};
    size_t next=0;
public:
    void reset(){
        SecureZeroMemory(pending.data(),sizeof pending);
        SecureZeroMemory(used.data(),sizeof used);
        next=0;
    }
    bool stage(Endpoint source,const Hello &msg,DWORD now,uint64_t generation=0){
        if(virtualPeer(source.ip)!=bool(generation))return false;
        const auto *nonce=msg.data()+20;
        for(const auto &entry:used)
            if(entry.source==source && now-entry.issued<=cookiePeriod &&
               equalBytes(entry.nonce.data(),nonce,16))return false;
        Pending *free=nullptr;
        for(auto &entry:pending){
            if(entry.source==source && equalBytes(entry.hello.data()+20,nonce,16)){
                free=&entry;break;
            }
            if(!free && (!entry.source.ip || now-entry.received>=waitMs))free=&entry;
        }
        if(!free)return false;
        *free={source,generation,now,msg};
        return true;
    }
    const Hello *find(Endpoint source,const Bytes *nonce,DWORD now,uint64_t generation=0)const{
        for(const auto &entry:pending)
            if(entry.source==source && entry.generation==generation && now-entry.received<waitMs &&
               now-getRoomInt(entry.hello.data()+84)<=cookiePeriod &&
               equalBytes(entry.hello.data()+20,nonce,16))return &entry.hello;
        return nullptr;
    }
    void consume(Endpoint source,const Hello &msg){
        auto &entry=used[next];
        next=(next+1)%used.size();
        entry.source=source;
        entry.issued=getRoomInt(msg.data()+84);
        std::memcpy(entry.nonce.data(),msg.data()+20,entry.nonce.size());
        // Other staged nonces for this exact socket predate this connection.
        for(auto &old:pending)if(old.source==source)old={};
    }
} confirmations;
void releasePeer(std::shared_ptr<Peer> &slot){
#ifndef KISAK_SP
    if(slot && slot->cards.own>=0){
        catalog.rows[slot->cards.own]={};
        catalog.version=0; // Wait for a new authoritative roster.
    }
#endif
    if(slot && slot->audit)slot->audit->log(slot->failed?"failed":"close");
    slot.reset();
}
void clearSession(){
    job.reset();
    for(auto &p:peers)releasePeer(p);
#ifndef KISAK_SP
    catalog={};
    receiver={};
    for(auto &card:localCards)if(card.id)card.id=Cards::Protocol::advance(cardSerial);
#endif
    SecureZeroMemory(key.data(),key.size());
    SecureZeroMemory(cookieSecret.data(),cookieSecret.size());
    SecureZeroMemory(confirmation.data(),confirmation.size());
    selectedLabel[0]=0;
    salt={};query={};server=protectedHost=false;target={};targetGeneration=0;
    lastTick=lastHello=lastOffer=since=0;
    SecureZeroMemory(query.data(),query.size());
    admission={};
    confirmations.reset();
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
bool createPeer(Endpoint remote,DWORD now,const Hello &offer,uint64_t generation,std::shared_ptr<Peer> *replace=nullptr){
    if(virtualPeer(remote.ip)!=bool(generation))return false;
    unsigned count=0,pending=0,fromIp=0;
    std::shared_ptr<Peer> *empty=nullptr;
    for(auto &p:peers){
        if(&p==replace){empty=&p;continue;}
        if(!p){if(!empty)empty=&p;continue;}
        if(p->remote==remote)return true;
        count++;
        if(!p->direct){
            ++pending;
            if(p->remote.ip==remote.ip)++fromIp;
        }
    }
    // Leave pending slots for other addresses. Established players never
    // consume this allowance. Each online route has its own virtual ID.
    const unsigned capacity=server?(Ice::sharedHost()?Ice::admissionCapacity():seatLimit.load()):1u;
    if(!empty || count>=capacity || pending>=maxPending || fromIp>=3)return false;
    auto p=std::make_shared<Peer>();
    p->remote=remote;p->server=server;p->key=key;p->generation=generation;
    if(generation && !Ice::bindKey(remote,p->key.data(),p->key.size(),generation))return false;
    std::memcpy(p->binding,offer.data(),sizeof p->binding);
    std::memcpy(p->nonce.data(),offer.data()+20,p->nonce.size());
    p->created=p->seen=now;p->lastStep=now-50;
    // Keep a previous LAN session intact if there is no negotiation slot.
    if(replace)releasePeer(*replace);
    *empty=std::move(p);
    return true;
}
// Called under guard. Start a bounded worker as soon as a flight arrives.
// Only progress() flushes the result and authorizes a route. A pending worker
// owns its work buffer and TLS context until the release/acquire handoff.
void scheduleStep(std::shared_ptr<Peer> &slot,DWORD now){
    auto &p=*slot;
    if(p.direct || p.busy.load(std::memory_order_acquire) || p.failed ||
       p.nOut || (p.tls && p.tls->ready()))return;
    if(!p.nIn && ((!p.started && p.server) || now-p.lastStep<50))return;
    if(workers.load()>=2)return;
    auto *task=new(std::nothrow) std::shared_ptr<Peer>(slot);
    if(!task){p.failed=true;return;}
    p.work.length=0;
    if(p.nIn){
        const auto &packet=p.in[p.firstIn];
        p.work.length=packet.length;
        std::memcpy(p.work.data,packet.data,packet.length);
        p.firstIn=(p.firstIn+1)%8;
        --p.nIn;
    }
    p.lastStep=now;p.busy.store(true,std::memory_order_release);++workers;
    if(!TrySubmitThreadpoolCallback(handshake,task,nullptr)){
        delete task;--workers;p.busy.store(false);p.failed=true;
    }
}
void beginHandshake(DWORD now){
    if(!createPeer(target,now,confirmation,targetGeneration)){fail("Unable to start secure connection.");return;}
    SecureZeroMemory(key.data(),key.size());
    state.store(SecureState::Handshake);
    since=now;
    rawSend(target,confirmation.data(),confirmation.size(),targetGeneration);
    if(auto *slot=lookup(target))scheduleStep(*slot,now);
}
// Only the owner of a live Online route can prove knowledge of the
// invitation. LAN uses its own address scope and carries no link proof.
bool checkAdmission(Endpoint ep,const Hello &msg){
    if(getRoomInt(msg.data()+52)!=NexoVersion::release)return false;
    if(!virtualPeer(ep.ip))return emptyBytes(msg.data()+56,28);
    Bytes tag[28]{};
    const bool ok=Ice::admissionTag(ep,msg.data(),tag) && equalBytes(tag,msg.data()+56,sizeof tag);
    SecureZeroMemory(tag,sizeof tag);
    return ok;
}
void serverControl(Endpoint source,Hello &msg,DWORD now){
    if(state.load()!=SecureState::Ready || !hosting())return;
    const Endpoint localPeer{getRoomInt(msg.data()+12),getRoomInt(msg.data()+16)};
    if(!localPeer.port || localPeer.port>65535 || !secureLocalTarget(localPeer,source))return;
    // Check the fixed envelope before spending a reply or MAC budget.
    if(msg[9]==Query){
        if(msg[10] || !emptyBytes(msg.data()+36,16) || !emptyBytes(msg.data()+84,36))return;
    }else if(msg[9]!=Confirm || msg[10]!=Bytes(protectedHost) ||
             now-getRoomInt(msg.data()+84)>cookiePeriod)return;
    const auto generation=virtualPeer(source.ip)?Ice::generation(source):0;
    if(virtualPeer(source.ip) && !generation)return;
    auto *prior=lookup(source);
    if(prior && (*prior)->generation!=generation){
        releasePeer(*prior);
        prior=nullptr;
    }
    if(prior){
        const auto &peer=**prior;
        // Ignore repeated confirms and keep active Online routes intact.
        // LAN reconnects from a reused port need a quiet period and new cookie.
        if(peer.direct && (virtualPeer(source.ip) || now-peer.seen<2000u))return;
        if(msg[9]==Confirm && (equalBytes(peer.nonce.data(),msg.data()+20,16) ||
           int(getRoomInt(msg.data()+84)-peer.created)<0))return;
    }
    if(!admission.allow(source.ip,msg[9]==Confirm,now))return;
    sockaddr_in addr{};int len=sizeof addr;
    if(virtualPeer(source.ip)){
        if(localPeer.port!=Ice::host.port)return;
    }else if(getsockname(ip_socket,reinterpret_cast<sockaddr*>(&addr),&len) ||
             ntohs(addr.sin_port)!=localPeer.port)return;
    Key mac{};
    if(msg[9]==Query){
        if(!checkAdmission(source,msg))return;
        msg[9]=Offer;
        msg[10]=protectedHost?1:0;
        std::memcpy(msg.data()+36,salt.data(),salt.size());
        if(virtualPeer(source.ip) && !Ice::admissionTag(source,msg.data(),msg.data()+56))return;
        putRoomInt(msg.data()+84,now);
        if(!makeCookie(msg,source,mac))return;
        std::memcpy(msg.data()+88,mac.data(),mac.size());
        rawSend(source,msg.data(),msg.size(),generation);
    }else if(msg[9]==Confirm){
        if(!makeCookie(msg,source,mac) || !equalBytes(mac.data(),msg.data()+88,mac.size()))return;
        confirmations.stage(source,msg,now,generation);
    }
}
void clientControl(Endpoint source,Hello &msg,DWORD now){
    const auto phase=state.load();
    if(!(target==source) || msg[9]!=Offer || msg[10]>1 ||
       (phase!=SecureState::Discovering && phase!=SecureState::Password && phase!=SecureState::Deriving) ||
       !equalBytes(msg.data()+12,query.data()+12,24))return;
    const bool password=msg[10]!=0;
    if((targetGeneration && Ice::generation(source)!=targetGeneration) || !checkAdmission(source,msg))return;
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
    // A completed worker owns just this association, never the next guest
    // who happens to reuse its virtual address. Dropping the slot is safe
    // while the worker retains its own shared_ptr. Never retire a new route.
    if(!p.current()){
        if(server)releasePeer(slot);else fail("Peer connection lost. Exchange a new code.");
        return;
    }
    if(p.direct){
        if(!server && virtualPeer(p.remote.ip) && Ice::count()!=1){
            fail("Peer connection lost. Exchange a new code.");return;
        }
        if(now-p.seen>idleTimeout || p.failed){
            if(server){Ice::retire(p.remote,p.generation);releasePeer(slot);}else fail("Secure connection lost.");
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
        if(server){Ice::retire(p.remote,p.generation);releasePeer(slot);}
        else fail(protectedHost?"Check the password or network connection.":"Secure connection timed out.");
        return;
    }
    if(p.busy.load(std::memory_order_acquire))return;
    if(p.failed){
        if(server){Ice::retire(p.remote,p.generation);releasePeer(slot);}
        else fail(protectedHost?"Check the password or network connection.":"Unable to establish secure connection.");
        return;
    }
    if(p.nOut && !p.server && !(p.tls && p.tls->ready()))
        rawSend(p.remote,confirmation.data(),confirmation.size(),p.generation);
    for(int i=0;i<p.nOut;++i)rawSend(p.remote,p.out[i].data,p.out[i].length,p.generation);
    p.nOut=0;
    if(p.tls && p.tls->ready()){
        if(p.generation && !Ice::established(p.remote,p.generation)){
            if(server)releasePeer(slot);else fail("Peer connection lost. Exchange a new code.");
            return;
        }
        p.direct=true;p.seen=now;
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
    scheduleStep(slot,now);
}
}

SecureState secureState(){return state.load();}
#ifndef KISAK_SP
void Cards::publishLocal(int seat,const Wire &card){
    if(unsigned(seat)>=4)return;
    if(!valid(card)){clearLocal(seat);return;}
    std::lock_guard<std::mutex> lock(guard);
    if(localCards[seat].data!=card)localCards[seat]={Protocol::advance(cardSerial),card};
}
void Cards::publishRank(int seat,int rank,int prestige){
    if(unsigned(seat)>=4)return;
    const bool known=unsigned(rank)<50 && unsigned(prestige)<=15;
    const auto level=Protocol::Byte(known?rank+1:0);
    const auto icon=Protocol::Byte(known?prestige:0);
    std::lock_guard<std::mutex> lock(guard);
    auto &entry=localCards[seat];
    if(!entry.data[0] || (entry.level==level && entry.prestige==icon))return;
    entry.level=level;entry.prestige=icon;
    entry.id=Protocol::advance(cardSerial);
}
void Cards::clearLocal(int seat){
    if(unsigned(seat)>=4)return;
    std::lock_guard<std::mutex> lock(guard);
    if(localCards[seat].data[0])localCards[seat]={Protocol::advance(cardSerial),{}};
}
void Cards::hostRoster(const RoomInfo &view,const Bindings &bindings){
    std::lock_guard<std::mutex> lock(guard);
    const int count=view.server.players;
    if(!server || secureState()!=SecureState::Ready || count<1 || count>seats)return;
    bool changed=!catalog.matches(&view);
    catalog.count=count;
    catalog.game=!view.inLobby;
    // Bind ownership exclusively from local loopback controllers and the
    // engine's accepted remote addresses. Never trust a guest-supplied index.
    for(auto &p:peers)if(p && p->direct){
        int owner=-1;
        for(int i=1;i<count;++i)if(bindings[i].remote==p->remote){
            if(owner!=-1){owner=-1;break;} // ambiguous endpoint
            owner=i;
        }
        if(p->failed)owner=-1;
        if(owner!=p->cards.own)changed=true;
        p->cards.own=owner;
    }
    for(int i=0;i<count;++i){
        const auto &b=bindings[i];
        Protocol::Picture picture{};
        if(unsigned(b.local)<4 && localCards[b.local].data[0])picture=localCards[b.local];
        else if(b.remote.port){
            const auto *p=NexoLan::lookup(b.remote);
            if(p && (*p)->direct && (*p)->cards.own==i)picture=(*p)->cards.uploaded;
        }
        auto &r=catalog.rows[i];
        const auto slot=catalog.game?Protocol::Byte(b.slot):Protocol::absent;
        if(r.slot!=slot || picture.id!=r.picture.id)changed=true;
        r.slot=slot;
        r.picture=picture;
        std::memcpy(r.name,view.players[i].name,sizeof r.name);
    }
    if(changed){
        for(int i=count;i<seats;++i)catalog.rows[i]={};
        catalog.version=Protocol::advance(cardSerial);
        for(auto &p:peers)if(p && p->direct && p->cards.acknowledged)p->cards.attempts=0;
    }
}
static bool visibleCardRow(int row){
    if(unsigned(row)>=seats || row>=catalog.count)return false;
    if(secureState()!=SecureState::Ready || !catalog.version)return false;
    if(server){
        if(!Lobby::host() || catalog.game)return false;
        // A room reply may have inserted a returning visitor earlier in
        // the visible list since the last publication. Never flash another
        // player's card, even for one frame or for identical display names.
        int i=Lobby::last.server.players;
        if(row>=i){
            for(const auto &v:Lobby::visitors)if(v.present && i++==row){
                const auto *p=NexoLan::lookup(v.endpoint);
                return p && (*p)->direct && !(*p)->failed && (*p)->cards.own==row &&
                    catalog.rows[row].picture.data[0];
            }
            return false;
        }
        if(row>=4 || catalog.rows[row].picture.id!=localCards[row].id)return false;
    }else if(!Lobby::guest() || !catalog.matches(roomInfo(target)))return false;
    return catalog.rows[row].picture.data[0]!=0;
}
bool Cards::lookup(int row,Wire &out){
    std::lock_guard<std::mutex> lock(guard);
    return visibleCardRow(row) && catalog.get(row,out);
}
bool Cards::rosterRank(int localSeat,int wireRow,int &rank,int &prestige){
    rank=prestige=-1;
    std::lock_guard<std::mutex> lock(guard);
    const Protocol::Picture *pic=nullptr;
    if(unsigned(localSeat)<4)pic=&localCards[localSeat];
    else if(localSeat==-1 && visibleCardRow(wireRow))pic=&catalog.rows[wireRow].picture;
    if(!pic || !pic->level || !pic->data[0])return false;
    rank=pic->level-1;
    prestige=pic->prestige;
    return true;
}
int Cards::ownRow(){
    std::lock_guard<std::mutex> lock(guard);
    return !server && secureState()==SecureState::Ready && Lobby::guest() &&
        catalog.matches(roomInfo(target))?receiver.own:-1;
}
bool Cards::lookupGame(int slot,Wire &out){
    if(unsigned(slot)>=seats || !gameTransportOwned())return false;
    std::lock_guard<std::mutex> lock(guard);
    if(secureState()!=SecureState::Ready || !catalog.game || !catalog.version)return false;
    for(int i=0;i<catalog.count;++i)if(catalog.rows[i].slot==slot)return catalog.get(i,out);
    return false;
}
#endif
const char *secureError(){return reason.load();}
bool secureActive(){return secureState()!=SecureState::Off || hosting() || gameTransportOwned();}
bool secureReady(Endpoint remote){
    std::lock_guard<std::mutex> lock(guard);
    auto *p=lookup(remote);
    return secureState()==SecureState::Ready && p && (*p)->direct && !(*p)->failed && (*p)->current();
}
void secureLimit(unsigned capacity){seatLimit.store((std::min)(capacity,unsigned(seats-1)));}
bool kickOnline(Endpoint remote,uint64_t instance){
    std::lock_guard<std::mutex> lock(guard);
    if(!instance || !server || !Lobby::host() || !Ice::sharedHost() ||
       !virtualPeer(remote.ip) || secureState()!=SecureState::Ready)return false;
    auto *slot=lookup(remote);
    if(!slot || (*slot)->generation!=instance || !(*slot)->direct || !(*slot)->current())return false;
    // Notice is best-effort. Revocation must succeed even on a failed path.
    if(!(*slot)->failed){
        const auto end=roomMessage(RoomType::Ended,1,zombies);
        (*slot)->tls->write(end.data(),end.size());
    }
    if(!Ice::revoke(remote,instance))return false;
    releasePeer(*slot);
    for(auto &v:Lobby::visitors)if(v.endpoint==remote)v={};
    return true;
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
        if(!advertisedLabel(expectedLabel))return fail("Invalid LAN session.");
        strcpy_s(selectedLabel,expectedLabel);
    }
    target=peer;
    if(virtualPeer(peer.ip) && !(targetGeneration=Ice::generation(peer)))
        return fail("Private room verification unavailable.");
    std::memcpy(query.data(),NexoVersion::hello,8);
    query[8]=Bytes(seats);query[9]=Query;
    putRoomInt(query.data()+12,peer.ip);
    putRoomInt(query.data()+16,peer.port);
    if(!randomBytes(query.data()+20,16))return fail("Unable to initialize session.");
    putRoomInt(query.data()+52,NexoVersion::release);
    if(virtualPeer(peer.ip) && !Ice::admissionTag(peer,query.data(),query.data()+56))
        return fail("Private room verification unavailable.");
    since=lastHello=GetTickCount();
    rawSend(target,query.data(),query.size(),targetGeneration);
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
    // A Windows tick can span several frames and several completed
    // negotiations. Keep the game timers in their original clock domain.
    using namespace std::chrono;
    const DWORD pump=DWORD(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
    if(pump==lastTick)return;
    lastTick=pump;
    const auto phase=state.load();
    if(phase==SecureState::Failed || phase==SecureState::Off || phase==SecureState::Ended)return;
    if(!server && !nearby(target.ip)){fail("Host is outside this network.");return;}
    if(targetGeneration && Ice::generation(target)!=targetGeneration){
        fail("Peer connection lost. Exchange a new code.");return;
    }
    if(phase==SecureState::Discovering){
        if(virtualPeer(target.ip) && Ice::count()!=1){fail("Peer connection lost. Exchange a new code.");return;}
        const bool shared=Ice::sharedGuest();
        if(now-since>=(shared?Ice::roomJoinMaxMs:virtualPeer(target.ip)?300000u:offerTimeout)){
            fail(shared?"Room not responding.":virtualPeer(target.ip)?"Host has not started the match. Retry.":"No secure LAN response. Check host and version.");
            return;
        }
        // The first hello can race ICE admission. Retry promptly, then
        // back off so a full group cannot flood a host that is still loading.
        const unsigned interval=now-since<300u?125u:
            shared?(now-since<1500u?250u:now-since<8000u?400u:1000u):400u;
        if(now-lastHello>=interval){
            lastHello=now;
            rawSend(target,query.data(),query.size(),targetGeneration);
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
            rawSend(target,query.data(),query.size(),targetGeneration);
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
#ifndef KISAK_SP
    if(state.load()==SecureState::Ready)sendCards(now);
#endif
}
bool secureSend(Endpoint to,const Bytes *data,size_t n){
    if(Lobby::waiting() && (!data || n!=RoomPacket{}.size() || !roomHeader(data,int(n),zombies)))return false;
    if(!data || !n || n>maxPlain || secureState()!=SecureState::Ready || !nearby(to.ip))return false;
    std::lock_guard<std::mutex> lock(guard);
    auto *found=lookup(to);
    if(!found || !(*found)->direct)return false;
    auto &p=**found;
    if(p.failed || !p.current())return false;
    const bool ok=p.tls->write(data,n);
#ifndef KISAK_SP
    if(ok && server && roomHeader(data,n,false) && (data[10]==Bytes(RoomType::Waiting) ||
       data[10]==Bytes(RoomType::Playing) || data[10]==Bytes(RoomType::Lobby))){
        p.cards.inspected=GetTickCount();
        p.cards.viewing=true;
    }
#endif
    if(ok && p.audit)p.audit->tx.payload(data,n);
    p.failed=p.tls->failed();
    return ok;
}
int secureReceive(Endpoint from,Bytes *data,int length,int capacity){
    if(!data || length<=0 || length>capacity)return 0;
    const bool meta=length==int(Hello{}.size()) && !std::memcmp(data,NexoVersion::hello,8);
    const bool exchange=Dtls::isExchange(data,size_t(length));
    const bool record=Dtls::isRecord(data,size_t(length));
    if(!secureActive()){
        if(virtualPeer(from.ip))return 0;
        // Discard late handshakes and room queries after leaving a session.
        if(meta || exchange || record || (length>=3 && data[0]>=20 && data[0]<=25 && data[1]==0xfe) || (length>=6 && !std::memcmp(data,"T5P1NX",6)))return 0;
        return length;
    }
    if((!record && !exchange && !meta) || size_t(length)>Dtls::maxDatagram || !from.port ||
       from.port>65535 || !nearby(from.ip))return 0;
    std::lock_guard<std::mutex> lock(guard);
    const DWORD now=GetTickCount();
    if(meta){
        // An independent room may admit known ICE routes before a map exists.
        if(Lobby::waiting() && !(Lobby::host() && Ice::sharedHost() && Ice::live(from.ip)))return 0;
        if(data[8]!=seats || data[11] || getRoomInt(data+52)!=NexoVersion::release)return 0;
        Hello msg;
        std::memcpy(msg.data(),data,msg.size());
        if(server)serverControl(from,msg,now);
        else clientControl(from,msg,now);
        return 0;
    }
    auto *found=lookup(from);
    const auto generation=virtualPeer(from.ip)?Ice::generation(from):0;
    if(virtualPeer(from.ip) && !generation)return 0;
    if(found && (*found)->generation!=generation){
        if(!server)return 0;
        releasePeer(*found);
        found=nullptr;
    }
    if(exchange){
        // The flight number determines the sender. The library validates
        // the actual PAKE payload. Drop stale nonces before the worker queue.
        if(length<=25 || length>int(maxHandshake) || data[8]<1 || data[8]>4 ||
           (data[8]&1)!=int(server))return 0;
        if(server && data[8]==1 && (!found || !equalBytes((*found)->nonce.data(),data+9,16))){
            if(found && (*found)->direct && (virtualPeer(from.ip) || now-(*found)->seen<2000u))return 0;
            auto *offer=confirmations.find(from,data+9,now,generation);
            if(!offer || !hosting() || state.load()!=SecureState::Ready)return 0;
            if(virtualPeer(from.ip)){
                // A virtual slot may have been retired and reassigned between
                // the cookie echo and this flight. Recheck its current owner.
                Hello current=*offer;
                current[9]=Offer;
                if(!checkAdmission(from,current))return 0;
            }
            if(!createPeer(from,now,*offer,generation,found))return 0;
            confirmations.consume(from,*offer);
            found=lookup(from);
        }
        if(!found || !equalBytes((*found)->nonce.data(),data+9,16))return 0;
    }
    if(!found)return 0;
    auto &p=**found;
    if(!p.direct){
        if(length<=int(maxHandshake) && p.nIn<8 && p.traffic.pending(now)){
            auto &flight=p.in[(p.firstIn+p.nIn)%8];
            flight.length=size_t(length);
            std::memcpy(flight.data,data,flight.length);
            ++p.nIn;
            scheduleStep(*found,now);
        }
        return 0;
    }
    if(p.failed || exchange)return 0;
    thread_local Bytes plain[maxPlain];
    // A lost Finished or acknowledgement can trigger a flight retry.
    // Keep these retries on the negotiation budget, outside the game path.
    if(!Dtls::isProtected(data,size_t(length))){
        if(length<=int(maxHandshake) && p.traffic.pending(now)){
            // ssl_read processes retransmissions only with a real output
            // buffer. Never dispatch a payload attached to an old flight.
            const int discarded=p.tls->step(data,size_t(length),plain,sizeof plain);
            if(discarded>0)SecureZeroMemory(plain,size_t(discarded));
            p.failed=discarded<0 || p.tls->failed();
        }
        return 0;
    }
    if(!p.tls->hasCid(data,size_t(length)) || !p.traffic.established(now,uint32_t(length)))return 0;
    // Each TLS object has one owner at a time. The fast path never queues
    // gameplay packets onto worker threads, and never returns wire bytes.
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
#ifndef KISAK_SP
    if(Cards::Protocol::control(plain,n)){
        if(!p.traffic.cosmetic(now)){
            SecureZeroMemory(plain,size_t(n));return 0;
        }
        if(server)p.cards.receive(plain,catalog,now,cardSerial);
        else if(from==target)receiver.receive(plain,catalog,now);
        // Cosmetic controls must never keep a disconnected game alive.
        if(p.audit){
            p.audit->rx.record(data,size_t(length),size_t(n));
            p.audit->rx.payload(plain,size_t(n));
        }
        SecureZeroMemory(plain,size_t(n));return 0;
    }
#endif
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
    if(Lobby::waiting() || (n>=4 && !std::memcmp(plain,"T5P1",4))){
        if(!p.traffic.roster(now) || !rosterPayload(plain,n,zombies,from,server)){
            SecureZeroMemory(plain,size_t(n));
            return 0;
        }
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
