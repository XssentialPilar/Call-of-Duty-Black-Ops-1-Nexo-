// One room URL, one ICE agent per joining PC. The socket is shared by
// libjuice. Never call libjuice from its registry callback.
namespace {
struct Knock { char host[33]{},guest[33]{}; };
struct Gate {
    std::mutex lock;
    Knock requests[48]{};
    unsigned size=0;
    void clear(){std::lock_guard<std::mutex> guard(lock);size=0;}
} gate;
struct InvitationRoom {
    std::unique_ptr<LinkIce> listener;
    Secret secret{};
    char link[maxCode]{};
    uint64_t deadline=0;
    bool forever=false,issued=false;
    void erase(){
        SecureZeroMemory(link,sizeof link);
        SecureZeroMemory(secret.data(),secret.size());
        deadline=0;
    }
    bool valid()const{return link[0] && (forever || GetTickCount64()<deadline);}
} shared;
std::atomic<unsigned> retiredMask{0},partyMask{0};
struct Member {
    char id[33]{};
    bool admitted=false;
};
Member members[seats]{};
void hex(const Byte *b,char *out){
    static constexpr char digits[]="0123456789abcdef";
    for(unsigned i=0;i<16;++i){
        out[i*2]=digits[b[i]>>4];out[i*2+1]=digits[b[i]&15];
    }
    out[32]=0;
}
bool identifier(const char *s){
    return s && std::strlen(s)==32 && std::strspn(s,"0123456789abcdef")==32;
}
void incoming(const juice_mux_binding_request_t *info,void*){
    if(!roomHost.load() || !info || !identifier(info->local_ufrag) || !identifier(info->remote_ufrag))return;
    std::lock_guard<std::mutex> guard(gate.lock);
    if(gate.size>=std::size(gate.requests))return;
    for(unsigned i=0;i<gate.size;++i)if(!std::strcmp(info->local_ufrag,gate.requests[i].host))return;
    auto &q=gate.requests[gate.size++];
    strcpy_s(q.host,info->local_ufrag);strcpy_s(q.guest,info->remote_ufrag);
}
// ICE usernames are public. Scope the two ICE passwords and the independent
// DTLS admission input to the fresh guest nonce and the current invitation.
struct Attributes {
    char host[33]{},guestPwd[33]{},hostPwd[33]{};
    Secret binding{};
    ~Attributes(){SecureZeroMemory(this,sizeof *this);}
    bool make(const Secret &key,const char *guest){
        char input[64]{};
        Secret digest{};Wipe wipe{digest.data(),digest.size()};
        auto derive=[&](const char *purpose,char *out){
            int n=std::snprintf(input,sizeof input,"NEXO-%s-%s-%s",zombies?"ZM":"MP",purpose,guest);
            if(n<=0 || n>=int(sizeof input) || !hash(key,reinterpret_cast<const Byte*>(input),n,digest))return false;
            if(out)hex(digest.data(),out);else binding=digest;
            return true;
        };
        return identifier(guest) && derive("route",host) && derive("sender",guestPwd) &&
               derive("listener",hostPwd) && derive("channel",nullptr);
    }
};
void stopSharedRoom(){
    if(roomHost.exchange(false))juice_mux_listen(nullptr,0,nullptr,nullptr);
    roomGuest=false;
    shared.listener.reset();shared.erase();shared.forever=shared.issued=false;
    gate.clear();retiredMask=0;partyMask=0;
    for(auto &entry:members)entry={};
}
bool connectSharedRoom(const char *code,bool stun){
    if(pending || active())return false;
    Code saved;
    DWORD n=sizeof saved.bytes;
    if(!parseLink(code,"room",saved.bytes,n))return false;
    auto p=std::make_unique<LinkIce>();
    Secret root{};Wipe scrub{root.data(),root.size()};
    if(!decode(saved.bytes,n,true,p->id,root,p->remote))return false;
    const char *addresses=std::strstr(p->remote,"a=candidate:");
    if(!addresses)return false;
    Byte random[16]{};
    if(!randomBytes(random,sizeof random))return false;
    char guest[33];hex(random,guest);
    Attributes attr;
    if(!attr.make(root,guest))return false;
    p->secret=attr.binding;p->stun=stun;
    char offer[JUICE_MAX_SDP_STRING_LEN]{};Wipe wipe{offer,sizeof offer};
    const int len=std::snprintf(offer,sizeof offer,"a=ice-ufrag:%s\r\na=ice-pwd:%s\r\n%s",attr.host,attr.hostPwd,addresses);
    if(len<=0 || len>=int(sizeof offer) || !gather(*p,false,guest,attr.guestPwd) ||
       juice_set_remote_description(p->agent,offer)!=JUICE_ERR_SUCCESS)return false;
    p->checking=GetTickCount();p->started=true;
    pending=std::move(p);exchange=std::make_unique<Exchange>();
    strcpy_s(exchange->sharedCode,code);
    roomGuest=true;
    return true;
}
void offerRoute(const Knock &request,int capacity){
    Attributes credentials;
    if(!credentials.make(shared.secret,request.guest) || std::strcmp(credentials.host,request.host))return;
    int free=-1,used=0;
    for(int i=1;i<seats;i++){
        if(!peers[i]){if(free==-1)free=i;continue;}
        if(!std::strcmp(members[i].id,request.guest))return;
        ++used;
    }
    if(free<0 || used>=capacity)return;
    auto p=std::make_unique<LinkIce>();
    p->hosting=true;p->secret=credentials.binding;
    char answer[160]{};Wipe wipe{answer,sizeof answer};
    // The next authenticated ICE binding check supplies the peer-reflexive
    // address. Do not send packets to any address taken from an invitation request.
    std::snprintf(answer,sizeof answer,"a=ice-ufrag:%s\r\na=ice-pwd:%s\r\na=ice-options:ice2\r\n",
                  request.guest,credentials.guestPwd);
    if(!gather(*p,true,credentials.host,credentials.hostPwd,answer))return;
    p->started=true;p->checking=GetTickCount();
    strcpy_s(members[free].id,request.guest);
    peers[free]=std::move(p);
}
}
bool createRoom(bool stun){
    if(active() || pending || shared.listener)return false;
    auto p=std::make_unique<LinkIce>();
    p->hosting=true;p->stun=stun;
    if(!gather(*p,true) || juice_mux_listen(nullptr,0,incoming,nullptr)!=JUICE_ERR_SUCCESS)return false;
    shared.listener=std::move(p);
    roomHost=true;
    return true;
}
bool sharedHost(){return roomHost.load();}
bool sharedGuest(){return roomGuest.load();}
bool roomUnavailable(){
    return sharedHost() && !shared.issued &&
           (shared.listener->state==JUICE_STATE_FAILED || GetTickCount()-shared.listener->created>=35000);
}
// A match with late entry disabled still admits slower lobby members.
// Authorization is scoped to the original live channel, not the next PC
// that happens to occupy the same virtual slot.
void clearParty(){partyMask=0;}
void includePlayer(Endpoint peer){
    if(!sharedHost() || !live(peer.ip) || peer.port!=host.port)return;
    std::lock_guard<std::mutex> guard(routes);
    auto *p=route(peer);
    if(p && p->established)partyMask.fetch_or(1u<<slot(peer.ip));
}
bool inParty(uint32_t ip){
    return sharedHost() && live(ip) && (partyMask.load()&(1u<<slot(ip)))!=0;
}
bool renewRoom(){
    if(!sharedHost() || !shared.listener->gathered)return false;
    char sdp[JUICE_MAX_SDP_STRING_LEN]{};Wipe wipe{sdp,sizeof sdp};
    if(juice_get_local_description(shared.listener->agent,sdp,sizeof sdp)!=JUICE_ERR_SUCCESS)return false;
    const char *addresses=std::strstr(sdp,"a=candidate:");
    if(!addresses)return false;
    // Reuse only the address encoding. The mux listener's actual password
    // is never published and no client connects as the gathering agent.
    char publicSdp[JUICE_MAX_SDP_STRING_LEN]{};Wipe clear{publicSdp,sizeof publicSdp};
    int written=std::snprintf(publicSdp,sizeof publicSdp,"a=ice-ufrag:room\r\na=ice-pwd:0000000000000000000000\r\n%s",addresses);
    Secret key{};Wipe scrub{key.data(),key.size()};
    Byte id[12]{};Code data;unsigned n=0;
    char next[maxCode]{};Wipe purge{next,sizeof next};
    if(written<=0 || written>=int(sizeof publicSdp) || !randomBytes(key.data(),32) || !randomBytes(id,12) ||
       !encode(publicSdp,true,id,key,data.bytes,n) || !linkText("room",data.bytes,n,next))return false;
    gate.clear();shared.erase();shared.secret=key;
    strcpy_s(shared.link,next);shared.issued=true;
    shared.deadline=GetTickCount64()+60000;
    // Routes which have already completed ICE keep their per-peer key.
    std::lock_guard<std::mutex> guard(routes);
    for(int i=1;i<seats;i++)if(peers[i] && !members[i].admitted){peers[i].reset();members[i]={};}
    return true;
}
bool setUnlimited(bool enabled){
    if(!sharedHost() || !shared.valid())return false;
    if(shared.forever && !enabled)shared.deadline=GetTickCount64()+60000;
    shared.forever=enabled;
    return true;
}
bool unlimited(){return sharedHost() && shared.forever;}
unsigned remaining(){
    auto now=GetTickCount64();
    return sharedHost() && !shared.forever && shared.deadline>now?unsigned((shared.deadline-now+999)/1000):0;
}
const char *roomCode(){
    if(!sharedHost())return nullptr;
    if(!shared.issued && !renewRoom())return nullptr;
    return shared.valid()?shared.link:nullptr;
}
void retire(Endpoint ep){
    if(sharedHost() && virtualPeer(ep.ip) && slot(ep.ip)>0 && slot(ep.ip)<seats)
        retiredMask.fetch_or(1u<<slot(ep.ip));
}
void service(int capacity){
    if(!sharedHost())return;
    Knock batch[8]{};
    unsigned count=0;
    {
        std::lock_guard<std::mutex> guard(gate.lock);
        count=(std::min)(gate.size,8u);
        for(unsigned i=0;i<count;++i)batch[i]=gate.requests[--gate.size];
    }
    const bool valid=shared.valid();
    if(!valid && shared.link[0])shared.erase();
    const unsigned retired=retiredMask.exchange(0);
    std::lock_guard<std::mutex> guard(routes);
    for(int i=1;i<seats;i++){
        auto &p=peers[i];
        if(!p)continue;
        const bool drop=retired&(1u<<i);
        if(drop || (!members[i].admitted && (!valid || GetTickCount()-p->checking>=roomCheckMs)) ||
           (!p->established && (p->state==JUICE_STATE_FAILED || GetTickCount()-p->checking>120000))){
            partyMask.fetch_and(~(1u<<i));liveMask.fetch_and(~(1u<<i));p.reset();members[i]={};
        }else if(!members[i].admitted && p->connected()){
            members[i].admitted=true;liveMask.fetch_or(1u<<i);
        }
    }
    for(unsigned i=0;i<count && capacity>0 && shared.valid();i++)offerRoute(batch[i],capacity);
}
