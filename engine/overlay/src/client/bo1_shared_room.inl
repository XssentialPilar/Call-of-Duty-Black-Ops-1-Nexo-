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
std::atomic<bool> reverseListener{false};
struct InvitationRoom {
    RoomPort::Owner mapping;
    Bridge::Lobby bridge;
    std::unique_ptr<LinkIce> listener,discovery,returnRoute;
    AddressMode mode=AddressMode::Local;
    bool triedDiscovery=false,publicRoute=false,received=false;
    int contact=-1;
    Contact progress=Contact::Idle;
    Secret secret{};
    char link[maxCode]{};
    char hints[JUICE_MAX_SDP_STRING_LEN]{};
    Knock simultaneous{};
    uint64_t nextProbe=0;
    uint64_t deadline=0;
    bool forever=false,issued=false;
    void erase(){
        bridge.clear();
        SecureZeroMemory(link,sizeof link);
        SecureZeroMemory(secret.data(),secret.size());
        deadline=0;publicRoute=received=false;
    }
    bool valid()const{return link[0] && (forever || GetTickCount64()<deadline);}
    void forgetRoute(){
        SecureZeroMemory(hints,sizeof hints);
        simultaneous={};nextProbe=0;
    }
} shared;
std::atomic<unsigned> retiredMask{0},partyMask{0};
struct Member {
    char id[33]{};
    bool admitted=false,outgoing=false;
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
    if((!roomHost.load() && !reverseListener.load()) || !info || !identifier(info->local_ufrag) || !identifier(info->remote_ufrag))return;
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
    bool make(const Secret &key,const char *guest,bool reverse=false){
        char input[64]{};
        Secret digest{};Wipe wipe{digest.data(),digest.size()};
        auto derive=[&](const char *purpose,char *out){
            int n=std::snprintf(input,sizeof input,"NEXO-%s-%s%s-%s",zombies?"ZM":"MP",reverse?"INV-":"",purpose,guest);
            if(n<=0 || n>=int(sizeof input) || !hash(key,reinterpret_cast<const Byte*>(input),n,digest))return false;
            if(out)hex(digest.data(),out);else binding=digest;
            return true;
        };
        return identifier(guest) && derive("route",host) && derive("sender",guestPwd) &&
               derive("listener",hostPwd) && derive("channel",nullptr);
    }
};
void stopSharedRoom(){
    shared.mapping.stop();
    bool waiting=reverseListener.exchange(false);
    if(roomHost.exchange(false) || waiting)juice_mux_listen(nullptr,0,nullptr,nullptr);
    {
        std::lock_guard<std::mutex> guard(routes);
        shared.bridge.close();
    }
    roomGuest=false;
    shared.discovery.reset();shared.returnRoute.reset();
    shared.triedDiscovery=false;shared.mode=AddressMode::Local;
    shared.contact=-1;shared.progress=Contact::Idle;
    shared.listener.reset();shared.erase();shared.forgetRoute();shared.forever=shared.issued=false;
    gate.clear();retiredMask=0;partyMask=0;
    for(auto &entry:members)entry={};
}
// A single-use guest link has exactly one outbound caller. Both sides can
// therefore start ICE checks with the same credentials before either hears
// from the other. Shared room links still use a fresh nonce per caller.
bool reverseCaller(const Secret &root,char (&user)[33]){
    static constexpr Byte label[]="NEXO-INV-caller";
    Secret result{};Wipe wipe{result.data(),result.size()};
    if(!hash(root,label,sizeof label-1,result))return false;
    hex(result.data(),user);return true;
}
bool dial(const char *code,bool reverse,std::unique_ptr<LinkIce> &p,bool internet=false){
    lastIssue=LinkIssue::None;
    if(!std::strncmp(code,zombies?"nexo://mp/":"nexo://zm/",10))return reject(LinkIssue::WrongMode);
    char expected[40]{};
    prefix(reverse?"guest":"room",expected);
    if(std::strncmp(code,expected,std::strlen(expected)))
        return reject(reverse?LinkIssue::NeedGuest:LinkIssue::NeedRoom);
    Code saved;
    DWORD n=sizeof saved.bytes;
    if(!parseLink(code,reverse?"guest":"room",saved.bytes,n))return reject(LinkIssue::Invalid);
    p=std::make_unique<LinkIce>();
    Secret root{};Wipe scrub{root.data(),root.size()};
    if(!decode(saved.bytes,n,true,p->id,root,p->remote))return reject(LinkIssue::Invalid);
    const char *addresses=std::strstr(p->remote,"a=candidate:");
    if(!addresses)return reject(LinkIssue::Invalid);
    if(reverse)for(int i=1;i<seats;++i)
        if(peers[i] && members[i].outgoing && !std::memcmp(peers[i]->id,p->id,sizeof p->id))
            return reject(LinkIssue::Duplicate);
    lastIssue=LinkIssue::Transport;
    char guest[33]{};
    Bridge::Token nonce{};
    if(reverse){
        if(!reverseCaller(root,guest))return false;
    }else{
        if(!randomBytes(nonce.data(),unsigned(nonce.size())))return false;
        hex(nonce.data(),guest);
    }
    Attributes attr;
    if(!attr.make(root,guest,reverse))return false;
    // A legacy link or a local-only selection on either PC never starts
    // a WebSocket. The marker occupies the existing dummy ICE username.
    constexpr char marker[]="a=ice-ufrag:brg1\r\n";
    bool assisted=internet && !reverse && !std::strncmp(p->remote,marker,sizeof marker-1);
    p->secret=attr.binding;p->hosting=reverse;p->stun=assisted;
    p->paths.eligible=assisted;
    char offer[JUICE_MAX_SDP_STRING_LEN]{};Wipe wipe{offer,sizeof offer};
    const int len=std::snprintf(offer,sizeof offer,"a=ice-ufrag:%s\r\na=ice-pwd:%s\r\n%s",attr.host,attr.hostPwd,addresses);
    if(len<=0 || len>=int(sizeof offer) || !gather(*p,reverse,guest,attr.guestPwd) ||
       juice_set_remote_description(p->agent,offer)!=JUICE_ERR_SUCCESS)return false;
    p->checking=GetTickCount();p->started=true;
    if(assisted){
        auto peer=std::make_unique<Bridge::Peer>();
        if(peer->guest(p->id,root,p->secret,nonce))p->bridge=std::move(peer);
    }
    lastIssue=LinkIssue::None;
    return true;
}
bool connectSharedRoom(const char *code,bool internet){
    if(pending || active() || shared.listener)return reject(LinkIssue::Busy);
    std::unique_ptr<LinkIce> p;
    if(!dial(code,false,p,internet))return false;
    pending=std::move(p);exchange=std::make_unique<Exchange>();
    strcpy_s(exchange->sharedCode,code);
    RoomPort::Candidates routesInLink;
    routesInLink.scan(pending->remote,0);
    exchange->publicRoute=routesInLink.global;
    roomGuest=true;
    return true;
}
std::unique_ptr<LinkIce> answerKnock(const Knock &request,bool reverse,const char *hints=nullptr){
    Attributes credentials;
    if(!credentials.make(shared.secret,request.guest,reverse) || std::strcmp(credentials.host,request.host))return {};
    auto p=std::make_unique<LinkIce>();
    p->hosting=!reverse;p->secret=credentials.binding;p->epoch=shared.bridge.epoch;
    p->paths.eligible=!reverse && shared.mode==AddressMode::Internet;
    char answer[JUICE_MAX_SDP_STRING_LEN]{};Wipe wipe{answer,sizeof answer};
    // Hints come exclusively from the room link already pasted by this user,
    // never from an incoming binding request. Otherwise learn the peer via ICE.
    int size=std::snprintf(answer,sizeof answer,"a=ice-ufrag:%s\r\na=ice-pwd:%s\r\n%s",
                  request.guest,credentials.guestPwd,hints?hints:"a=ice-options:ice2\r\n");
    if(size<=0 || size>=int(sizeof answer))return {};
    if(!gather(*p,true,credentials.host,credentials.hostPwd,answer))return {};
    p->started=true;p->checking=GetTickCount();
    return p;
}
void offerRoute(const Knock &request,int capacity){
    int free=-1,used=0;
    for(int i=1;i<seats;i++){
        if(!peers[i]){if(free==-1)free=i;continue;}
        if(!std::strcmp(members[i].id,request.guest))return;
        ++used;
    }
    if(free<0 || used>=capacity)return;
    auto p=answerKnock(request,false);
    if(!p)return;
    shared.received=true;
    strcpy_s(members[free].id,request.guest);
    peers[free]=std::move(p);
}
// Only service() may allocate a route. The transport thread may deliver
// established records but cannot admit a player or extend an invitation.
void pollHostRequests(int capacity){
    auto &lobby=shared.bridge;
    Bridge::Message message;
    for(unsigned i=0;i<12 && lobby.owner.pipe->take(true,message);++i){
        if(capacity<=0 || !shared.valid())continue;
        Bridge::Token nonce{},proof{};
        if(!lobby.request(message,nonce,proof))continue;
        Knock request{};hex(nonce.data(),request.guest);
        Attributes attr;
        if(!attr.make(shared.secret,request.guest) ||
           !lobby.verify(nonce,message.uid,proof,attr.binding))continue;
        strcpy_s(request.host,attr.host);
        offerRoute(request,capacity);
        for(int seat=1;seat<seats;++seat){
            auto &p=peers[seat];
            if(!p || p->epoch!=lobby.epoch || std::strcmp(members[seat].id,request.guest))continue;
            if(!p->bridge || (!p->established && !p->bridge->seen && p->bridge->proof!=proof)){
                auto peer=std::make_unique<Bridge::Peer>();
                if(!peer->accept(lobby,attr.binding,message.uid,proof))break;
                p->bridge=std::move(peer);
            }
            if(p->bridge->proof==proof){
                p->bridge->direct=p->direct();
                p->bridge->send(Bridge::Confirm);
            }
            break;
        }
    }
}
void pollHostRecords(){
    auto &pipe=shared.bridge.owner.pipe;
    if(!pipe)return;
    Bridge::Message message;
    for(unsigned i=0;i<96 && pipe->take(false,message);++i){
        for(int seat=1;seat<seats;++seat){
            auto &p=peers[seat];
            if(p && p->bridge && p->bridge->matches(message)){p->relay(message);break;}
        }
    }
    for(int seat=1;seat<seats;++seat){
        auto &p=peers[seat];
        if(p && p->bridge)p->tickBridge();
    }
}
void pollGuestBridge(LinkIce &p){
    Bridge::Message message;
    // Other guests on the channel may be introducing themselves.
    for(unsigned i=0;i<12 && p.bridge->pipe->take(true,message);++i){}
    for(unsigned i=0;i<64 && p.bridge->pipe->take(false,message);++i)p.relay(message);
    p.tickBridge();
}
bool listenForLink(AddressMode mode,bool reverse){
    if(active() || pending || shared.listener)return false;
    auto p=std::make_unique<LinkIce>();
    p->hosting=!reverse;
    if(!gather(*p,true) || juice_mux_listen(nullptr,0,incoming,nullptr)!=JUICE_ERR_SUCCESS)return false;
    shared.listener=std::move(p);
    shared.mode=mode;
    if(reverse)reverseListener=true;
    else{
        if(mode==AddressMode::Internet && randomBytes(shared.bridge.id,sizeof shared.bridge.id))
            shared.bridge.owner.open(shared.bridge.id);
        roomHost=true;
    }
    return true;
}
}
bool createRoom(AddressMode mode){return listenForLink(mode,false);}
bool createGuestLink(AddressMode mode){return listenForLink(mode,true);}
bool reversePending(AddressMode mode){
    if(!pending || !sharedGuest() || active() || pending->connected())return false;
    const auto *addresses=std::strstr(pending->remote,"a=candidate:");
    if(!addresses)return false;
    char hints[JUICE_MAX_SDP_STRING_LEN]{};Wipe wipe{hints,sizeof hints};
    strcpy_s(hints,addresses);
    cancel();
    if(!createGuestLink(mode))return false;
    strcpy_s(shared.hints,hints);
    return true;
}
bool waitingForHost(){return reverseListener.load();}
bool sharedHost(){return roomHost.load();}
bool sharedGuest(){return roomGuest.load();}
Routes routesInUse(){
    std::lock_guard<std::mutex> guard(routes);
    Routes result;
    const auto now=Bridge::clockMs();
    for(const auto &p:peers){
        if(!p || !p->established)continue;
        const auto &paths=p->paths;
        const auto &policy=paths.policy;
        result.configured|=paths.remoteTurn || (paths.account && paths.account->available());
        if(policy.enabled){
            if(!policy.healthy(policy.active,now))++result.checking;
            else if(policy.active==Paths::Web)++result.web;
            else if(policy.active==Paths::Alternate && policy.q[Paths::Alternate].turn)++result.turn;
            else ++result.direct;
        }else if(p->bridge && p->bridge->pipe->online && GetTickCount64()-p->bridge->last<5000 &&
                 p->bridge->wantsRelay(p->direct()))++result.web;
        else if(p->direct())++result.direct;
        else ++result.checking;
    }
    return result;
}
unsigned relayCount(){
    const auto usage=routesInUse();
    return usage.web+usage.turn;
}
BridgeState bridgeState(){
    if(relayCount())return BridgeState::Relayed;
    std::shared_ptr<Bridge::Pipe> pipe;
    if(sharedHost())pipe=shared.bridge.owner.pipe;
    else if(pending && pending->bridge)pipe=pending->bridge->pipe;
    else if(sharedGuest()){
        std::lock_guard<std::mutex> guard(routes);
        if(peers[0] && peers[0]->bridge)pipe=peers[0]->bridge->pipe;
    }
    if(!pipe)return BridgeState::Off;
    if(pipe->online)return BridgeState::Listening;
    return pipe->failed?BridgeState::Unavailable:BridgeState::Connecting;
}
bool publicRoute(){
    if(sharedGuest())return exchange && exchange->publicRoute;
    return (sharedHost() || waitingForHost()) && shared.valid() && shared.publicRoute &&
           roomPort()!=PortState::Changed;
}
PortState roomPort(){
    if(!shared.issued && shared.discovery && !shared.discovery->gathered &&
       shared.discovery->state!=JUICE_STATE_FAILED && GetTickCount()-shared.discovery->created<4000)
        return PortState::Checking;
    return shared.mapping.status();
}
bool roomUnavailable(){
    return (sharedHost() || waitingForHost()) && !shared.issued &&
           (shared.listener->state==JUICE_STATE_FAILED || GetTickCount()-shared.listener->created>=35000);
}
// Called only on an explicit "Generate new link". Recheck missing or lost
// routes on the same listener without disturbing admitted guests. Do not
// silently rotate a valid URL on a timer or repeat a rejected port request.
bool refreshRoomRoute(){
    if(!sharedHost() || !shared.issued || shared.mode==AddressMode::Local)return false;
    const auto state=roomPort();
    const bool lost=state==PortState::Changed;
    if(!lost && !(shared.mode==AddressMode::Internet && shared.triedDiscovery && !shared.mapping.observed))
        return false;
    if(lost)shared.mapping.stop();
    shared.discovery.reset();shared.triedDiscovery=false;
    gate.clear();shared.erase();shared.issued=false;
    shared.listener->created=GetTickCount();
    return true;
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
    if((!sharedHost() && !waitingForHost()) || !shared.listener->gathered)return false;
    char sdp[JUICE_MAX_SDP_STRING_LEN]{};Wipe wipe{sdp,sizeof sdp};
    if(juice_get_local_description(shared.listener->agent,sdp,sizeof sdp)!=JUICE_ERR_SUCCESS)return false;
    const char *addresses=std::strstr(sdp,"a=candidate:");
    if(!addresses)return false;
    // Reuse only the address encoding. The mux listener's actual password
    // is never published and no client connects as the gathering agent.
    char publicSdp[JUICE_MAX_SDP_STRING_LEN]{};Wipe clear{publicSdp,sizeof publicSdp};
    char extra[128]{};
    RoomPort::Endpoint4 advertised{};
    if(shared.mode!=AddressMode::Local && !shared.mapping.extra(addresses,extra,advertised))return false;
    if(shared.mode==AddressMode::Internet && shared.mapping.needsDiscovery()){
        // A second agent uses the same mux socket. Keep the original local
        // addresses usable even if DNS, STUN or the public network is down.
        if(!shared.triedDiscovery){
            shared.triedDiscovery=true;
            auto probe=std::make_unique<LinkIce>();
            probe->stun=true;
            if(gather(*probe,true))shared.discovery=std::move(probe);
        }
        if(shared.discovery){
            auto &probe=*shared.discovery;
            if(!probe.gathered && probe.state!=JUICE_STATE_FAILED && GetTickCount()-probe.created<4000)return false;
            char found[JUICE_MAX_SDP_STRING_LEN]{};Wipe erase{found,sizeof found};
            if(juice_get_local_description(probe.agent,found,sizeof found)==JUICE_ERR_SUCCESS)
                shared.mapping.reflexive(found,extra);
        }
    }
    bool assisted=sharedHost() && shared.mode==AddressMode::Internet && shared.bridge.owner.pipe;
    int written=std::snprintf(publicSdp,sizeof publicSdp,"a=ice-ufrag:%s\r\na=ice-pwd:0000000000000000000000\r\n%s%s",
                              assisted?"brg1":"room",extra,addresses);
    Secret key{};Wipe scrub{key.data(),key.size()};
    Byte id[12]{};Code data;unsigned n=0;
    char next[maxCode]{};Wipe purge{next,sizeof next};
    if(assisted)std::memcpy(id,shared.bridge.id,12);
    if(written<=0 || written>=int(sizeof publicSdp) || !randomBytes(key.data(),32) || (!assisted && !randomBytes(id,12)) ||
       !encode(publicSdp,true,id,key,data.bytes,n) || !linkText(waitingForHost()?"guest":"room",data.bytes,n,next))return false;
    if(waitingForHost() && shared.hints[0]){
        Attributes attr;
        if(!reverseCaller(key,shared.simultaneous.guest) ||
           !attr.make(key,shared.simultaneous.guest,true))return false;
        strcpy_s(shared.simultaneous.host,attr.host);
        shared.returnRoute.reset();shared.nextProbe=0;
    }
    gate.clear();shared.erase();shared.secret=key;
    if(assisted && !shared.bridge.issue(key)){shared.erase();return false;}
    RoomPort::Candidates available;
    available.scan(publicSdp,0);
    shared.publicRoute=available.global;
    shared.mapping.advertised=advertised;
    strcpy_s(shared.link,next);shared.issued=true;
    shared.deadline=GetTickCount64()+60000;
    // Routes which have already completed ICE keep their per-peer key.
    std::lock_guard<std::mutex> guard(routes);
    for(int i=1;i<seats;i++)if(peers[i] && !members[i].admitted && !members[i].outgoing){peers[i].reset();members[i]={};}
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
    return (sharedHost() || waitingForHost()) && !shared.forever && shared.deadline>now?unsigned((shared.deadline-now+999)/1000):0;
}
const char *roomCode(){
    if(!sharedHost() && !waitingForHost())return nullptr;
    if(roomPort()==PortState::Changed)return nullptr;
    if(!shared.issued && !renewRoom())return nullptr;
    return shared.valid()?shared.link:nullptr;
}
// Reverse links are single-use. Only the listener changes sides. The game
// host remains the DTLS server, the lobby owner and the authority on seats.
bool pollGuestLink(){
    if(!waitingForHost())return false;
    if(!roomCode()){
        if(shared.issued || roomUnavailable())stopSharedRoom();
        return false;
    }
    auto &p=shared.returnRoute;
    if(p && (p->state==JUICE_STATE_FAILED || GetTickCount()-p->checking>=roomCheckMs))p.reset();
    if(!p && shared.hints[0]){
        if(GetTickCount64()<shared.nextProbe)return false;
        shared.nextProbe=GetTickCount64()+1000;
        p=answerKnock(shared.simultaneous,true,shared.hints);
    }else if(!p){
        for(unsigned i=0;i<8 && !p;++i){
            Knock next{};
            {
                std::lock_guard<std::mutex> guard(gate.lock);
                if(!gate.size)break;
                next=gate.requests[--gate.size];
            }
            p=answerKnock(next,true);
        }
    }
    if(!p || !p->connected() || !shared.valid())return false;
    reverseListener=false;
    juice_mux_listen(nullptr,0,nullptr,nullptr);
    shared.listener.reset();shared.discovery.reset();shared.erase();shared.forgetRoute();gate.clear();
    std::lock_guard<std::mutex> guard(routes);
    peers[0]=std::move(p);roomGuest=true;liveMask=1;
    return true;
}
Contact guestContact(){return shared.progress;}
Contact inboundContact(){
    if(!sharedHost())return Contact::Idle;
    std::lock_guard<std::mutex> guard(routes);
    bool checking=false;
    for(int i=1;i<seats;++i){
        if(!peers[i] || members[i].outgoing || peers[i]->established)continue;
        // A validated invitation reached the host. ICE alone is not a seat.
        if(members[i].admitted)return Contact::Verifying;
        checking=true;
    }
    return checking?Contact::Checking:shared.received?Contact::Previous:Contact::Idle;
}
bool contactGuest(const char *link,int capacity){
    if(capacity<1)return reject(LinkIssue::Capacity);
    if(!sharedHost() || pending || shared.progress==Contact::Checking)return reject(LinkIssue::Busy);
    char code[maxCode]{};Wipe wipe{code,sizeof code};
    if(!normalize(link,code))return reject(LinkIssue::Invalid);
    int free=-1,used=0;
    std::lock_guard<std::mutex> guard(routes);
    for(int i=1;i<seats;++i){
        if(!peers[i]){if(free<0)free=i;}
        else ++used;
    }
    if(free<0 || used>=capacity)return reject(LinkIssue::Capacity);
    std::unique_ptr<LinkIce> p;
    if(!dial(code,true,p))return false;
    peers[free]=std::move(p);members[free]={};members[free].outgoing=true;
    shared.contact=free;shared.progress=Contact::Checking;
    return true;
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
    const bool valid=shared.valid() && roomPort()!=PortState::Changed;
    if(!valid && shared.link[0])shared.erase();
    const unsigned retired=retiredMask.exchange(0);
    std::lock_guard<std::mutex> guard(routes);
    for(int i=1;i<seats;i++){
        auto &p=peers[i];
        if(!p)continue;
        const bool drop=retired&(1u<<i);
        if(drop || (!members[i].admitted && ((!valid && !members[i].outgoing) ||
           GetTickCount()-p->checking>=roomCheckMs)) ||
           (!p->established && (p->failed() || GetTickCount()-p->checking>120000))){
            if(i==shared.contact){shared.progress=Contact::Failed;shared.contact=-1;}
            partyMask.fetch_and(~(1u<<i));liveMask.fetch_and(~(1u<<i));p.reset();members[i]={};
        }else if(!members[i].admitted && p->connected()){
            members[i].admitted=true;liveMask.fetch_or(1u<<i);
            if(i==shared.contact)shared.progress=Contact::Verifying;
        }else if(i==shared.contact && p->established){
            shared.progress=Contact::Idle;shared.contact=-1;
        }
    }
    for(unsigned i=0;i<count && capacity>0 && shared.valid();i++)offerRoute(batch[i],capacity);
    if(shared.bridge.owner.pipe){
        pollHostRequests(valid?capacity:0);
        pollHostRecords();
    }
}
