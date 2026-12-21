// Each PC has a separate ICE route, even with a shared room invitation.
// Neither STUN nor an invitation code is a substitute for the DTLS handshake.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define JUICE_STATIC
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <bcrypt.h>
#include <wincrypt.h>
#include <ncrypt.h>
#include <cstdlib>
#include "bo1_admission.h"
#pragma comment(lib, "Crypt32.lib")
#pragma comment(lib, "Ncrypt.lib")
#include <juice/juice.h>
#include <atomic>
#include <memory>
#include <mutex>
#include <algorithm>
#include "bo1_lan.h"
#include "bo1_p2p.h"

namespace NexoLan::Ice {
namespace {
using Byte=unsigned char;
using Secret=std::array<Byte,32>;
constexpr unsigned fragment=1220, maxWire=16384+37, header=10;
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
// Binary ICE payload. On the wire both directions have an authenticated
// envelope or an OAEP label tied to the intended recipient's request.
constexpr unsigned common=3+12, auth=16;
struct Code {
    Byte bytes[318]{};
    ~Code(){SecureZeroMemory(bytes,sizeof bytes);}
};
bool digit(char c){return letterOrDigit(c) || c=='/' || c=='+';}
bool addressOK(const Byte *a,unsigned n){
    if(n==16)return (a[0]&0xe0)==0x20 || (a[0]&0xfe)==0xfc;
    if(n!=4 || a[0]==0 || a[0]==127 || a[0]>=224 || a[3]==255 ||
       (a[0]==169 && a[1]==254) || (a[0]==192 && a[1]==0 && a[2]==2))return false;
    return true;
}
bool encode(const char *sdp,bool offer,const Byte *id,const Secret &secret,Byte *out,unsigned &length){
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
    // Reserve the first slots for server-reflexive addresses on hosts with many NICs.
    for(int reflexive=1;reflexive>=0;--reflexive){
        for(auto line=sdp;line && b[2]<limitAddresses;){
            auto p=line;
            line=std::strstr(line,"\r\n");
            if(line)line+=2;
            char ip[64]{},type[10]{};
            unsigned port=0;
            if(sscanf_s(p,"a=candidate:%*s 1 UDP %*u %63s %u typ %9s",ip,64u,&port,type,10u)!=3 ||
               std::strcmp(type,reflexive?"srflx":"host") || port<1024 || port>65535)continue;
            const unsigned len=std::strchr(ip,':')?16:4;
            if(InetPtonA(len==4?AF_INET:AF_INET6,ip,b+used+3)!=1 || !addressOK(b+used+3,len))continue;
            b[used]=Byte(len|reflexive);b[used+1]=Byte(port>>8);b[used+2]=Byte(port);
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
// 1220 + 10 framing + 8 UDP + 40 IPv6 = 1278. Store normal commands
// inline and reuse the ring, including when a frame stalls during a map load.
struct Datagram {
    Byte small[fragment];
    std::unique_ptr<Byte[]> large;
    int size=0;
    Byte *storage(){return size>int(fragment)?large.get():small;}
};
struct LinkIce {
    juice_agent_t *agent=nullptr;
    std::atomic<int> state{JUICE_STATE_DISCONNECTED};
    std::atomic<bool> gathered{false};
    bool hosting=false,started=false,stun=false,established=false;
    uint32_t created=GetTickCount(),checking=0,serial=0;
    unsigned checkLimit=roomCheckMs;
    bool checkFailed=false; // Latched on the menu thread, never by a transport callback.
    Secret secret{};
    Byte id[12]{};
    char remote[JUICE_MAX_SDP_STRING_LEN]{};
    std::mutex lock;
    Datagram ring[64]{};
    unsigned head=0,used=0;
    Assembly assemblies[4]{};
    ~LinkIce(){
        if(agent)juice_destroy(agent);
        SecureZeroMemory(secret.data(),secret.size());
        SecureZeroMemory(remote,sizeof remote);
    }
    bool connected()const{
        const int s=state.load();
        return started && (s==JUICE_STATE_CONNECTED || s==JUICE_STATE_COMPLETED);
    }
    void packet(const Byte *p,size_t n){
        if(n<=header || n>header+fragment || p[0]!=0x90 || p[1]!='N' || p[2]!=1)return;
        const unsigned part=p[3],size=unsigned(p[4])*256+p[5],offset=fragment*part;
        if(size>maxWire || offset>=size || n-header!=(std::min)(fragment,size-offset))return;
        const uint32_t seq=getRoomInt(p+6);
        std::lock_guard<std::mutex> guard(lock);
        if(size>fragment){
            auto &a=assemblies[seq%4];
            const auto now=GetTickCount();
            if(!a.mask || a.seq!=seq || now-a.seen>750){
                a.seq=seq;a.seen=now;a.mask=0;a.size=size;
            }
            if(size!=a.size || (a.mask&(1u<<part)))return;
            std::memcpy(a.data+offset,p+header,n-header);
            a.mask|=1u<<part;
            if(a.mask!=(1u<<((size+fragment-1)/fragment))-1)return;
            a.mask=0;p=a.data;
        }else p+=header;
        auto &slot=ring[(head+used)%64];
        if(size>fragment && !slot.large){
            slot.large.reset(new(std::nothrow) Byte[maxWire]);
            if(!slot.large)return;
        }
        slot.size=int(size);
        std::memcpy(slot.storage(),p,size);
        if(used==64)head=(head+1)%64;
        else ++used;
    }
};
std::mutex routes;
std::unique_ptr<LinkIce> pending;
std::unique_ptr<LinkIce> peers[seats];
std::atomic<bool> roomHost{false},roomGuest{false};
std::atomic<unsigned> liveMask{0};
unsigned roundRobin=0;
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
    juice_set_log_level(JUICE_LOG_LEVEL_NONE);
    juice_config_t config{};
    config.concurrency_mode=mux?JUICE_CONCURRENCY_MODE_MUX:JUICE_CONCURRENCY_MODE_POLL;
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
        for(int i=0;i<seats;++i)retired[i]=std::move(peers[i]);
    }
}
bool begin(bool asHost,bool stun,const char *input){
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
Phase phase(){
    if(!pending)return Phase::Idle;
    auto &p=*pending;auto &x=*exchange;
    if(p.started){
        // A late callback must never resurrect a failed or cancelled attempt.
        if(p.checkFailed || p.state==JUICE_STATE_FAILED || !checkRemainingMs()){
            p.checkFailed=true;
            return Phase::Failed;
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
    if(!encode(sdp,p.hosting,p.id,p.secret,ticket.payload,len))return false;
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
bool bindKey(Endpoint ep,Byte *key,size_t length){
    std::lock_guard<std::mutex> guard(routes);
    auto *p=route(ep);
    Secret mix{};Wipe wipe{mix.data(),mix.size()};
    if(!p || p->established || !p->connected() || length!=mix.size() || !hash(p->secret,key,unsigned(length),mix))return false;
    std::memcpy(key,mix.data(),length);return true;
}
// The DTLS association now owns this pair. Re-entering its retained lobby
// uses the same association and does not require a second invitation key.
void established(Endpoint ep){
    std::lock_guard<std::mutex> guard(routes);
    if(auto *p=route(ep)){
        p->established=true;
        SecureZeroMemory(p->secret.data(),p->secret.size());
    }
}
bool send(Endpoint ep,const Byte *data,size_t n){
    if(!data || !n || n>maxWire)return false;
    std::lock_guard<std::mutex> guard(routes);
    auto *p=route(ep);
    if(!p || !p->connected())return false;
    Byte frame[header+fragment]={0x90,'N',1,0,Byte(n>>8),Byte(n)};
    putRoomInt(frame+6,++p->serial);
    for(size_t i=0;i<n;i+=fragment){
        size_t size=(std::min)(n-i,size_t(fragment));
        frame[3]=Byte(i/fragment);
        std::memcpy(frame+header,data+i,size);
        if(juice_send(p->agent,reinterpret_cast<const char*>(frame),header+size)!=JUICE_ERR_SUCCESS)return false;
    }
    return true;
}
int receive(Endpoint &from,Byte *data,int capacity){
    if(!active() || !data || capacity<1)return 0;
    std::lock_guard<std::mutex> guard(routes);
    for(unsigned k=0;k<seats;++k){
        auto i=(roundRobin+k)%seats;
        auto *p=peers[i].get();
        // A callback may complete between service() and this poll. Leave its
        // first datagram queued until the main thread admits the route.
        if(!p || !(liveMask.load()&(1u<<i)) || !p->connected())continue;
        std::lock_guard<std::mutex> lock(p->lock);
        if(!p->used)continue;
        auto &packet=p->ring[p->head];
        const int length=packet.size;
        if(length<=capacity)std::memcpy(data,packet.storage(),length);
        p->head=(p->head+1)%64;--p->used;roundRobin=(i+1)%seats;
        if(length<=capacity){from={host.ip+i,host.port};return length;}
    }
    return 0;
}
static bool copyLink(const char *code){
    if(!code || !*code)return false;
    auto owner=GetActiveWindow();
    if(!owner){
        DWORD pid=0;
        owner=GetForegroundWindow();
        if(!owner || !GetWindowThreadProcessId(owner,&pid) || pid!=GetCurrentProcessId())return false;
    }
    if(!OpenClipboard(owner))return false;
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
        if(!ok)GlobalFree(memory);
    }
    CloseClipboard();
    return ok;
}
bool copyRoom(){return copyLink(roomCode());}
bool copy(){
    const bool ok=copyLink(visibleCode());
    if(ok && phase()==Phase::Receipt)receiptSent();
    return ok;
}
static bool pasteLink(bool asHost,bool stun,bool shared){
    if(!OpenClipboard(nullptr))return false;
    char code[maxCode]{};
    Wipe wipe{code,sizeof code};
    bool valid=false;
    if(auto h=GetClipboardData(CF_UNICODETEXT)){
        const auto size=(std::min)(size_t(GlobalSize(h)/sizeof(wchar_t)),size_t(maxCode));
        if(auto text=static_cast<const wchar_t*>(GlobalLock(h))){
            for(size_t i=0;i<size && text[i]<128;++i){
                if(!text[i]){valid=true;break;}
                code[i]=char(text[i]);
            }
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    return valid && (shared?joinRoom(code,stun):importCode(asHost,stun,code));
}
bool pasteRoom(bool stun){return pasteLink(false,stun,true);}
bool paste(bool asHost,bool stun){return pasteLink(asHost,stun,false);
}
static bool normalize(const char *text,char (&code)[maxCode]){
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
    if(!n || std::strncmp(code,"nexo://",7) || std::strstr(code+7,"://"))return false;
    return true;
}
bool joinRoom(const char *text,bool stun){
    char code[maxCode]{};
    Wipe wipe{code,sizeof code};
    return normalize(text,code) && connectSharedRoom(code,stun);
}
bool retryRoomRoute(unsigned remainingMs){
    if(!remainingMs || remainingMs>roomRetryWindowMs || !sharedGuest() || active() ||
       !pending || !exchange || !exchange->sharedCode[0])return false;
    char code[maxCode]{};
    Wipe wipe{code,sizeof code};
    strcpy_s(code,exchange->sharedCode);
    const bool stun=pending->stun;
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
