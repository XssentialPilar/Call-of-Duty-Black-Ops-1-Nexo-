// One room URL, one ICE agent per joining PC. The socket is shared by
// libjuice. Never call libjuice from its registry callback.
namespace {
struct Knock { char host[33]{},guest[33]{}; };
struct Gate {
    std::mutex lock;
    Knock requests[48]{};
    // Independent of established clients and their packet budgets. A full
    // queue preserves the oldest outstanding requests, including ICE retries.
    NexoLan::Ingress::Bucket<64,48> budget;
    unsigned size=0,head=0;
    Knock &at(unsigned offset){return requests[(head+offset)%std::size(requests)];}
    Knock pop(){
        Knock result=at(0);
        head=(head+1)%std::size(requests);
        --size;
        return result;
    }
    void clear(){std::lock_guard<std::mutex> guard(lock);size=head=0;budget={};}
} gate;
std::atomic<bool> reverseListener{false};
std::atomic<bool> preferBridge{false},pinnedBridge{false};

// Room kind 3 has no ICE section, not even a placeholder candidate. The
// original format rejects both this kind and a candidate count of zero.
// Reuse the room key, identifier and integrity check from the current URL.
constexpr Byte bridgeKind=3,autoKind=4;
std::atomic<unsigned> availableSeats{0};
std::atomic<bool> closedToNew{false};
constexpr unsigned bridgePayload=common+32;
bool privateCode(Code &data,const Byte *id,const Secret &key,char (&out)[maxCode],bool privateOnly=true){
    auto *b=data.bytes;
    b[0]=privateOnly?bridgeKind:autoKind;b[1]=Byte(seats);b[2]=0;
    std::memcpy(b+3,id,12);std::memcpy(b+common,key.data(),32);
    Secret tag{};Wipe clear{tag.data(),tag.size()};
    if(!hash(key,b,bridgePayload,tag))return false;
    std::memcpy(b+bridgePayload,tag.data(),auth);
    return linkText("room",b,bridgePayload+auth,out);
}
bool privateRoom(const Byte *b,unsigned n,Byte *id,Secret &key){
    if(n!=bridgePayload+auth || (b[0]!=bridgeKind && b[0]!=autoKind) || b[1]!=seats || b[2])return false;
    std::memcpy(id,b+3,12);std::memcpy(key.data(),b+common,32);
    Secret tag{};Wipe clear{tag.data(),tag.size()};
    if(!hash(key,b,bridgePayload,tag))return false;
    unsigned diff=0;
    for(unsigned i=0;i<auth;++i)diff|=tag[i]^b[bridgePayload+i];
    return !diff;
}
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
// A per-invitation random peer nonce, authenticated by the binding and
// DTLS Finished. Never use nicknames, hardware IDs or IPs for revocation.
std::array<std::array<char,33>,seats> revoked{};
unsigned revokedCount=0,revokedCursor=0;
bool revokedSession(const char *id){
    for(unsigned i=0;i<revokedCount;++i)if(!std::strcmp(id,revoked[i].data()))return true;
    return false;
}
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
    if(pinnedBridge || (!roomHost.load() && !reverseListener.load()) || !info || !identifier(info->local_ufrag) || !identifier(info->remote_ufrag))return;
    std::lock_guard<std::mutex> guard(gate.lock);
    if(gate.size>=std::size(gate.requests))return;
    for(unsigned i=0;i<gate.size;++i)if(!std::strcmp(info->local_ufrag,gate.at(i).host))return;
    if(!gate.budget.take(GetTickCount()))return;
    auto &q=gate.at(gate.size++);
    strcpy_s(q.host,info->local_ufrag);strcpy_s(q.guest,info->remote_ufrag);
}
// ICE usernames are public. Scope the two ICE passwords and the independent
// DTLS admission input to the fresh guest nonce and the current invitation.
struct Attributes {
    char host[33]{},guestPwd[33]{},hostPwd[33]{};
    Secret binding{};
    ~Attributes(){SecureZeroMemory(this,sizeof *this);}
    bool make(const Secret &key,const char *guest,bool reverse=false,const char *expected=nullptr){
        char input[96]{};
        Secret digest{};Wipe wipe{digest.data(),digest.size()};
        auto derive=[&](const char *purpose,char *out){
            int n=std::snprintf(input,sizeof input,"NEXO-BO1/%s/%s/%s%s/%s",NexoVersion::text,zombies?"ZM":"MP",reverse?"INV-":"",purpose,guest);
            if(n<=0 || n>=int(sizeof input) || !hash(key,reinterpret_cast<const Byte*>(input),n,digest))return false;
            if(out)hex(digest.data(),out);else binding=digest;
            return true;
        };
        // Reject unrelated ICE routing tags before computing the three secrets.
        if(!identifier(guest) || !derive("route",host))return false;
        if(expected && std::strcmp(host,expected))return false;
        return derive("sender",guestPwd) &&
               derive("listener",hostPwd) && derive("channel",nullptr);
    }
};
void stopSharedRoom(){
    closedToNew=false;availableSeats=0;
    SecureZeroMemory(revoked.data(),sizeof revoked);revokedCount=revokedCursor=0;
    shared.mapping.stop();
    bool waiting=reverseListener.exchange(false);
    const bool hosting=roomHost.exchange(false);
    if((hosting || waiting) && shared.listener && shared.listener->agent)
        juice_mux_listen(nullptr,0,nullptr,nullptr);
    pinnedBridge=false;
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
    static constexpr auto &label=NexoVersion::caller;
    Secret result{};Wipe wipe{result.data(),result.size()};
    if(!hash(root,label,sizeof label-1,result))return false;
    hex(result.data(),user);return true;
}
bool dial(const char *code,bool reverse,std::unique_ptr<LinkIce> &p,bool internet=false){
    lastIssue=LinkIssue::None;
    if(!code || std::strncmp(code,NexoVersion::scheme,sizeof(NexoVersion::scheme)-1))
        return reject(LinkIssue::Version);
    if(!std::strncmp(code+sizeof(NexoVersion::scheme)-1,zombies?"mp/":"zm/",3))return reject(LinkIssue::WrongMode);
    char expected[40]{};
    prefix(reverse?"guest":"room",expected);
    if(std::strncmp(code,expected,std::strlen(expected)))
        return reject(reverse?LinkIssue::NeedGuest:LinkIssue::NeedRoom);
    Code saved;
    DWORD n=sizeof saved.bytes;
    if(!parseLink(code,reverse?"guest":"room",saved.bytes,n))return reject(LinkIssue::Invalid);
    p=std::make_unique<LinkIce>();
    Secret root{};Wipe scrub{root.data(),root.size()};
    p->bootstrap=saved.bytes[0]==bridgeKind || saved.bytes[0]==autoKind;
#if !defined(NEXO_LOCAL_ROUTE_FIXTURE)
    if(!p->bootstrap || reverse)return reject(LinkIssue::Privacy);
#endif
    p->relayOnly=saved.bytes[0]==bridgeKind || (p->bootstrap && bridgeOnly());
    p->paths.eligible=p->bootstrap && !p->relayOnly;
    const char *addresses=nullptr;
    if(p->bootstrap){
        if(reverse || !internet)return reject(LinkIssue::Privacy);
        if(!privateRoom(saved.bytes,n,p->id,root))return reject(LinkIssue::Invalid);
    }else{
        // Enforce the local preference before gathering anything, including
        // when the caller was handed a direct link from an older client.
        if(bridgeOnly())return reject(LinkIssue::Privacy);
        if(!decode(saved.bytes,n,true,p->id,root,p->remote))return reject(LinkIssue::Invalid);
        addresses=std::strstr(p->remote,"a=candidate:");
        if(!addresses)return reject(LinkIssue::Invalid);
    }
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
        // The guest may opt out independently. This bit is inside the
        // encrypted hello and the binding, so it cannot be downgraded in transit.
        if(p->bootstrap)nonce[0]=Byte((nonce[0]&0x7f)|(p->relayOnly?0x80:0));
        hex(nonce.data(),guest);
    }
    Attributes attr;
    if(!attr.make(root,guest,reverse))return false;
    if(p->bootstrap){
        p->secret=attr.binding;
        auto peer=std::make_unique<Bridge::Peer>();
        if(!peer->guest(p->id,root,p->secret,nonce))return reject(LinkIssue::BridgeUnavailable);
        p->bridge=std::move(peer);
        p->checking=GetTickCount();p->started=true;
        lastIssue=LinkIssue::None;
        return true;
    }
    // A local-only selection on either PC never starts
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
    pinnedBridge=pending->relayOnly;
    roomGuest=true;
    return true;
}
std::unique_ptr<LinkIce> answerKnock(const Knock &request,bool reverse,const char *hints=nullptr){
    Attributes credentials;
    if(!credentials.make(shared.secret,request.guest,reverse,request.host))return {};
    auto p=std::make_unique<LinkIce>();
    p->hosting=!reverse;p->secret=credentials.binding;p->epoch=shared.bridge.epoch;
    if(shared.listener && shared.listener->bootstrap){
        if(reverse || hints)return {};
        p->bootstrap=true;
        p->relayOnly=pinnedBridge || request.guest[0]>='8';
        p->paths.eligible=!p->relayOnly;p->started=true;p->checking=GetTickCount();
        return p;
    }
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
    if(closedToNew || revokedSession(request.guest))return;
    int free=-1,used=0,pendingCount=0;
    for(int i=1;i<seats;i++){
        if(!peers[i]){if(free==-1)free=i;continue;}
        if(!std::strcmp(members[i].id,request.guest))return;
        if(!peers[i]->established)++pendingCount;
        ++used;
    }
    if(free<0 || used>=capacity || pendingCount>=4)return;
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
    p->relayOnly=preferBridge.load();
    p->bootstrap=!reverse && mode==AddressMode::Internet;
#if defined(NEXO_LOCAL_ROUTE_FIXTURE)
    p->bootstrap=p->relayOnly;
#else
    if(!p->bootstrap)return reject(LinkIssue::Privacy);
#endif
    if(p->bootstrap || p->relayOnly){
        if(reverse || mode!=AddressMode::Internet)return reject(LinkIssue::Privacy);
        // No libjuice agent, mux listener, router mapping or STUN in this mode.
        if(!randomBytes(shared.bridge.id,sizeof shared.bridge.id))return reject(LinkIssue::BridgeUnavailable);
        shared.bridge.owner.open(shared.bridge.id);
        if(!shared.bridge.owner.pipe){shared.bridge.close();return reject(LinkIssue::BridgeUnavailable);}
        pinnedBridge=p->relayOnly;shared.mode=mode;shared.listener=std::move(p);
        roomHost=true;lastIssue=LinkIssue::None;
        return true;
    }
    pinnedBridge=false;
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
void setBridgeOnly(bool enabled){preferBridge=enabled;}
bool bridgeOnly(){
    return (sharedHost() || sharedGuest() || waitingForHost())?pinnedBridge.load():preferBridge.load();
}
bool createRoom(AddressMode mode){return listenForLink(mode,false);}
bool createGuestLink(AddressMode mode){return listenForLink(mode,true);}
bool reversePending(AddressMode mode){
    if(bridgeOnly())return reject(LinkIssue::Privacy);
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
            else if(policy.active==Paths::Alternate && !paths.routeKnown)++result.checking;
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
    if(!sharedHost() || closedToNew || (shared.listener && shared.listener->bootstrap) || pinnedBridge || !shared.issued || shared.mode==AddressMode::Local)return false;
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
// Isolate all ICE, STUN and gateway operations from the private URL path.
static bool prepareAddressLink(bool assisted,RoomPort::Endpoint4 &advertised,char (&publicSdp)[JUICE_MAX_SDP_STRING_LEN]){
    if(!shared.listener->gathered || !shared.listener->agent)return false;
    char sdp[JUICE_MAX_SDP_STRING_LEN]{};Wipe wipe{sdp,sizeof sdp};
    if(juice_get_local_description(shared.listener->agent,sdp,sizeof sdp)!=JUICE_ERR_SUCCESS)return false;
    const char *addresses=std::strstr(sdp,"a=candidate:");
    if(!addresses)return false;
    // Reuse only the address encoding. The mux listener's actual password
    // is never published and no client connects as the gathering agent.
    char extra[128]{};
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
    int written=std::snprintf(publicSdp,sizeof publicSdp,"a=ice-ufrag:%s\r\na=ice-pwd:0000000000000000000000\r\n%s%s",
                              assisted?"brg1":"room",extra,addresses);
    return written>0 && written<int(sizeof publicSdp);
}
bool renewRoom(){
    if((!sharedHost() && !waitingForHost()) || !shared.listener)return false;
    const bool assisted=sharedHost() && shared.mode==AddressMode::Internet && shared.bridge.owner.pipe;
    if(closedToNew)return false;
    const bool relayOnly=shared.listener->relayOnly;
    const bool addressFree=shared.listener->bootstrap;
    RoomPort::Endpoint4 advertised{};
    char publicSdp[JUICE_MAX_SDP_STRING_LEN]{};Wipe clear{publicSdp,sizeof publicSdp};
    if(addressFree){
        if(!assisted || !shared.bridge.owner.pipe->online)return false;
    }else if(!prepareAddressLink(assisted,advertised,publicSdp))return false;
    Secret key{};Wipe scrub{key.data(),key.size()};
    Byte id[12]{};Code data;unsigned n=0;
    char next[maxCode]{};Wipe purge{next,sizeof next};
    if(assisted)std::memcpy(id,shared.bridge.id,12);
    if(!randomBytes(key.data(),32) || (!assisted && !randomBytes(id,12)))return false;
    if(addressFree){
        if(!privateCode(data,id,key,next,relayOnly))return false;
    }else if(!encode(publicSdp,true,id,key,data.bytes,n,shared.mode!=AddressMode::Local) ||
             !linkText(waitingForHost()?"guest":"room",data.bytes,n,next))return false;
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
    // A replacement invitation revokes incomplete admissions. A reachable
    // ICE socket alone does not mean the password and DTLS checks passed.
    // Keep authenticated players and independently invited reverse guests.
    std::lock_guard<std::mutex> guard(routes);
    for(int i=1;i<seats;i++)if(peers[i] && !peers[i]->established && !members[i].outgoing){
        const auto mask=~(1u<<i);
        liveMask.fetch_and(mask);partyMask.fetch_and(mask);retiredMask.fetch_and(mask);
        peers[i].reset();members[i]={};
    }
    return true;
}
unsigned admissionCapacity(){return closedToNew?0:availableSeats.load();}
bool roomLocked(){return sharedHost() && closedToNew;}
void lockRoom(){
    if(!sharedHost())return;
    closedToNew=true;
    gate.clear();
    shared.erase();shared.forever=false;shared.issued=true;
    std::lock_guard<std::mutex> lock(routes);
    for(int i=1;i<seats;++i)if(peers[i] && !peers[i]->established){
        const unsigned mask=~(1u<<i);
        liveMask.fetch_and(mask);partyMask.fetch_and(mask);retiredMask.fetch_and(mask);
        peers[i].reset();members[i]={};
    }
}
bool unlockRoom(){
    if(!roomLocked())return false;
    closedToNew=false;
    if(renewRoom())return true;
    lockRoom();return false;
}
bool revoke(Endpoint ep,uint64_t instance){
    if(!sharedHost() || !instance || !virtualPeer(ep.ip) || ep.port!=host.port)return false;
    {
        std::lock_guard<std::mutex> lock(routes);
        auto *p=route(ep);
        const int i=slot(ep.ip);
        if(i<=0 || i>=seats || !p || !p->established || p->instance!=instance)return false;
        strcpy_s(revoked[revokedCursor].data(),33,members[i].id);
        revokedCursor=(revokedCursor+1)%seats;
        if(revokedCount<seats)++revokedCount;
        liveMask.fetch_and(~(1u<<i));partyMask.fetch_and(~(1u<<i));retiredMask.fetch_and(~(1u<<i));
        peers[i].reset();members[i]={};
    }
    // Destroy the old admission secret. Reopening always creates a new one.
    lockRoom();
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
    if(closedToNew)return nullptr;
    if(shared.listener && shared.listener->bootstrap && (!shared.bridge.owner.pipe || !shared.bridge.owner.pipe->online))return nullptr;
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
                next=gate.pop();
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
#ifndef NEXO_LOCAL_ROUTE_FIXTURE
    return reject(LinkIssue::Privacy);
#endif
    if(bridgeOnly())return reject(LinkIssue::Privacy);
    if(capacity<1)return reject(LinkIssue::Capacity);
    if(!sharedHost() || pending || shared.progress==Contact::Checking)return reject(LinkIssue::Busy);
    char code[maxCode]{};Wipe wipe{code,sizeof code};
    if(!normalize(link,code))return false;
    if(closedToNew)return reject(LinkIssue::Privacy);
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
void retire(Endpoint ep,uint64_t instance){
    if(!sharedHost() || !instance)return;
    std::lock_guard<std::mutex> guard(routes);
    auto *p=route(ep);
    if(p && p->instance==instance && slot(ep.ip)>0)retiredMask.fetch_or(1u<<slot(ep.ip));
}
void service(int capacity){
    if(!sharedHost())return;
    availableSeats=capacity>0?unsigned((std::min)(capacity,seats-1)):0;
    Knock batch[8]{};
    unsigned count=0;
    {
        std::lock_guard<std::mutex> guard(gate.lock);
        count=(std::min)(gate.size,8u);
        for(unsigned i=0;i<count;++i)batch[i]=gate.pop();
    }
    const bool valid=!closedToNew && shared.valid() && roomPort()!=PortState::Changed;
    if(!valid && shared.link[0])shared.erase();
    std::lock_guard<std::mutex> guard(routes);
    const unsigned retired=retiredMask.exchange(0);
    for(int i=1;i<seats;i++){
        auto &p=peers[i];
        if(!p)continue;
        const bool drop=retired&(1u<<i);
        if(drop || (!valid && !p->established && !members[i].outgoing) || (!members[i].admitted && ((!valid && !members[i].outgoing) ||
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
    if(!pinnedBridge)for(unsigned i=0;i<count && capacity>0 && shared.valid();i++)offerRoute(batch[i],capacity);
    if(shared.bridge.owner.pipe){
        pollHostRequests(valid?capacity:0);
        pollHostRecords();
    }
}
