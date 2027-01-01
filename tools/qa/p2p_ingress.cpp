// Standalone Win32 fixture. No sockets, agents, external services or user keys.
// Replace filtered_ice.cpp + secure_lan.cpp in the Win32 transport fixture.
#ifndef NEXO_TEST_KEY
#error Only build in the isolated transport fixture.
#endif
#define NEXO_TEST_MEMORY_PIPE 1
#include "bo1_p2p.cpp"
#include <cassert>
SOCKET ip_socket=INVALID_SOCKET;
namespace NexoLan {
bool gameTransportOwned(){return false;}
bool secureLabel(char (&)[25]){return false;}
bool secureReady(Endpoint){return false;}
bool secureSend(Endpoint,const unsigned char *,unsigned){return false;}
}
#include "bridge_ingress.inl"
// Syntactic CID records for the queue only. dtls_profile.cpp checks real
// ciphertext and authentication with wolfSSL on both ends.
template<size_t N> static void cidRecord(unsigned char (&record)[N]){
    using NexoLan::Dtls;
    static_assert(N>=Dtls::wireSize(1) && N<=Dtls::maxDatagram);
    constexpr auto body=N-Dtls::headerSize;
    record[0]=Dtls::recordType;
    for(unsigned i=0;i<Dtls::cidSize;++i)record[1+i]=static_cast<unsigned char>(i+1);
    record[Dtls::headerSize-2]=static_cast<unsigned char>(body>>8);
    record[Dtls::headerSize-1]=static_cast<unsigned char>(body);
    assert(Dtls::isProtected(record,N) && Dtls::isRecord(record,N));
}
static void sharedJoin(){
    using namespace NexoLan::Ice;
    // Drive real envelopes through two in-memory pipes without a Web worker.
    Bridge::Lobby lobby;
    Bridge::Peer server;
    lobby.owner.pipe=std::make_shared<Bridge::Pipe>();
    lobby.owner.pipe->online=true;
    pending=std::make_unique<LinkIce>();
    exchange=std::make_unique<Exchange>();
    exchange->sharedCode[0]='x';
    pending->started=true;pending->checking=GetTickCount();roomGuest=true;
    pending->bridge=std::make_unique<Bridge::Peer>();
    auto &guest=*pending->bridge;
    guest.pipe=std::make_shared<Bridge::Pipe>();
    guest.pipe->online=true;
    Secret root{1},binding{2};
    guest.nonce[0]=3;
    assert(lobby.issue(root) && guest.keys.setup(binding,false));
    assert(Bridge::derive(root,"knock",guest.hello));
    auto take=[](Bridge::Pipe &p,const char *sender){
        assert(!p.out.empty());
        auto m=std::move(p.out.front());p.out.pop_front();
        p.outgoing-=m.body.size();m.uid=sender;
        return m;
    };
    Bridge::Token nonce{},proof{};
    assert(phase()==Phase::Checking && !hostChallengeReceived());
    auto request=take(*guest.pipe,"guest");
    assert(lobby.request(request,nonce,proof) && !lobby.verify(nonce,"guest",proof,binding));
    auto challenge=take(*lobby.owner.pipe,"host");
    pending->relay(challenge);
    assert(hostChallengeReceived() && phase()==Phase::Checking && !active());
    request=take(*guest.pipe,"guest");
    assert(lobby.request(request,nonce,proof) && lobby.verify(nonce,"guest",proof,binding));
    assert(server.accept(lobby,binding,"guest",proof) && server.send(Bridge::Confirm));
    auto confirmation=take(*server.pipe,"host");
    pending->relay(confirmation);
    guest.pipe->online=false;
    assert(phase()==Phase::Checking);
    guest.pipe->online=true;
    pending->checking=GetTickCount();
    assert(phase()==Phase::Connected && !hostChallengeReceived() && !active());
    assert(!pending->established);
    cancel();
    assert(!hostChallengeReceived() && phase()==Phase::Idle);
}
static void privateJoin(){
    using namespace NexoLan::Ice;
    setBridgeOnly(true);
    assert(!createRoom(AddressMode::Local) && !createGuestLink(AddressMode::Internet));
    assert(!begin(false,true) && linkIssue()==LinkIssue::Privacy);
    assert(createRoom(AddressMode::Internet) && sharedHost() && bridgeOnly());
    auto hostPipe=shared.bridge.owner.pipe;
    assert(hostPipe && !roomCode() && !shared.listener->agent && !shared.discovery);
    hostPipe->online=true;
    setBridgeOnly(false);
    assert(bridgeOnly() && roomCode() && !publicRoute() && !refreshRoomRoute());
    std::string url=roomCode();
    assert(!contactGuest(url.c_str(),1) && linkIssue()==LinkIssue::Privacy);
    Code data;
    DWORD n=sizeof data.bytes;
    assert(parseLink(url.c_str(),"room",data.bytes,n) && n==bridgePayload+auth);
    Byte id[12]{};Secret root{};
    assert(privateRoom(data.bytes,n,id,root) && !std::memcmp(shared.bridge.id,id,12));
    char sdp[JUICE_MAX_SDP_STRING_LEN]{};
    assert(!decode(data.bytes,n,true,id,root,sdp)); // Old clients cannot fall back.
    data.bytes[2]=1;
    assert(!privateRoom(data.bytes,n,id,root));
    data.bytes[2]=0;data.bytes[n-1]^=1;
    assert(!privateRoom(data.bytes,n,id,root));
    std::unique_ptr<LinkIce> guest;
    assert(!dial(url.c_str(),false,guest,false) && linkIssue()==LinkIssue::Privacy);
    assert(dial(url.c_str(),false,guest,true));
    assert(guest->relayOnly && !guest->agent && !guest->remote[0] && !guest->paths.eligible);
    auto guestPipe=guest->bridge->pipe;
    guestPipe->online=true;
    auto deliver=[](Bridge::Pipe &sender,Bridge::Pipe &receiver,bool hello){
        assert(!sender.out.empty());
        auto &q=hello?receiver.hello:receiver.in;
        auto &m=sender.out.front();
        m.uid=hello?"guest":"host";
        sender.outgoing-=m.body.size();receiver.incoming+=m.body.size();
        q.push_back(std::move(m));sender.out.pop_front();
    };
    for(int step=0;step<2;++step){
        guest->tickBridge();
        deliver(*guestPipe,*hostPipe,true);
        service(1);
        deliver(*hostPipe,*guestPipe,false);
        pollGuestBridge(*guest);
    }
    assert(guest->connected() && !guest->direct());
    service(1);
    const NexoLan::Endpoint remote{host.ip+1,host.port};
    assert(live(remote.ip) && peers[1] && !peers[1]->agent && peers[1]->relayOnly);
    const auto instance=generation(remote);
    assert(instance && !generation({remote.ip,1}));
    assert(!established(remote,0) && !established(remote,instance+1));
    retire(remote,instance+1);
    service(1);
    assert(!bindKey(remote,root.data(),root.size(),instance+1));
    assert(!send(remote,root.data(),root.size(),instance+1));
    assert(generation(remote)==instance && established(remote,instance));
    assert(!peers[1]->paths.account && !peers[1]->paths.created);
    assert(routesInUse().web==1 && routesInUse().turn==0 && routesInUse().direct==0);
    Byte record[Paths::wireSize]{};
    cidRecord(record);
    assert(!peers[1]->sendOn(Paths::Primary,record,sizeof record,1,false));
    assert(!peers[1]->sendOn(Paths::Alternate,record,sizeof record,1,false));
    assert(send(remote,record,sizeof record));
    while(!hostPipe->out.empty())deliver(*hostPipe,*guestPipe,false);
    pollGuestBridge(*guest);
    auto *packet=guest->incoming.pop();
    assert(packet && packet->path==Paths::Web && packet->size==sizeof record &&
           !std::memcmp(packet->storage(),record,sizeof record));
    hostPipe->online=false;
    assert(!roomCode() && !renewRoom() && !send(remote,record,sizeof record));
    hostPipe->online=true;
    const NexoLan::Endpoint other{host.ip+2,host.port};
    if(NexoLan::seats>2){
        peers[2]=std::make_unique<LinkIce>();members[2].admitted=true;liveMask.fetch_or(4);
        assert(generation(other) && generation(other)!=instance);
    }
    assert(setUnlimited(true) && renewRoom() && roomCode() && url!=roomCode());
    assert(generation(remote)==instance && !generation(other) && !live(other.ip));
    assert(live(remote.ip) && !shared.listener->agent && !shared.discovery);
    // Lock even a previously unlimited URL. Only the authenticated slot
    // survives. A stale UI action cannot revoke a replacement generation.
    assert(unlimited() && admissionCapacity()==1);
    url=roomCode();
    const Secret oldSecret=shared.secret;
    lockRoom();
    assert(roomLocked() && !roomCode() && !renewRoom() && !admissionCapacity() &&
           shared.secret==Secret{} && !unlimited() && generation(remote)==instance);
    assert(unlockRoom() && !roomLocked() && roomCode() && url!=roomCode() &&
           shared.secret!=oldSecret && generation(remote)==instance);
    const std::string idToRevoke=members[1].id;
    assert(identifier(idToRevoke.c_str()) && !revokedSession(idToRevoke.c_str()));
    assert(!revoke(remote,instance+1) && generation(remote)==instance);
    url=roomCode();
    assert(revoke(remote,instance) && roomLocked() && !roomCode() && !generation(remote));
    assert(!live(remote.ip) && !send(remote,record,sizeof record,instance));
    assert(unlockRoom() && roomCode() && url!=roomCode() && revokedSession(idToRevoke.c_str()));
    shared.deadline=GetTickCount64();
    service(1);
    assert(!roomCode() && !remaining() && shared.secret==Secret{});
    assert(renewRoom() && roomCode());
    url=roomCode();
    reset();
    assert(!revokedSession(idToRevoke.c_str()));
    assert(!bridgeOnly() && joinRoom(url.c_str(),true) && bridgeOnly());
    assert(!reversePending(AddressMode::Internet) && retryRoomRoute(roomRetryWindowMs));
    assert(bridgeOnly() && pending->relayOnly && !pending->agent && !pending->paths.eligible);
    reset();
    assert(!bridgeOnly());
    // Standard room payloads remain readable but do not initiate direct
    // checks on a PC that has opted out of disclosing its addresses.
    unsigned length=0;
    const char *legacy="a=ice-ufrag:brg1\r\na=ice-pwd:0000000000000000000000\r\n"
                       "a=candidate:1 1 UDP 2130706431 192.168.1.20 3048 typ host\r\n";
    assert(encode(legacy,true,id,root,data.bytes,length) && decode(data.bytes,length,true,id,root,sdp));
    char link[maxCode]{};
    assert(linkText("room",data.bytes,length,link));
    setBridgeOnly(true);
    assert(!joinRoom(link,true) && linkIssue()==LinkIssue::Privacy && !pending);
    setBridgeOnly(false);
    std::puts("PASS bridge-only routing, link expiry, lock, refresh and revocation");
}
static void automaticJoin(){
    using namespace NexoLan::Ice;
    setBridgeOnly(false);
    assert(createRoom(AddressMode::Internet) && !bridgeOnly() && shared.listener->bootstrap);
    assert(shared.bridge.owner.pipe && !shared.listener->agent && !shared.discovery);
    shared.bridge.owner.pipe->online=true;
    assert(roomCode() && !publicRoute());
    // Reserve up to the remaining seat count, with an independent four-
    // handshake cap even in the larger MP lobby. Only use memory pipes.
    for(int capacity:{1,NexoLan::seats-1}){
        for(int i=1;i<=7;++i){
            Knock request{};
            Bridge::Token nonce{};
            nonce[0]=Byte(i);
            hex(nonce.data(),request.guest);
            Attributes attr;
            assert(attr.make(shared.secret,request.guest));
            strcpy_s(request.host,attr.host);
            offerRoute(request,capacity);
        }
        int reserved=0;
        for(const auto &p:peers)if(p){
            ++reserved;
            assert(!p->established && !p->agent && !p->paths.leg && !p->paths.created);
        }
        assert(reserved==(std::min)(4,capacity));
        lockRoom();
        for(const auto &p:peers)assert(!p);
        assert(unlockRoom() && roomCode());
    }
    const std::string link=roomCode();
    Code data;
    DWORD n=sizeof data.bytes;
    assert(parseLink(link.c_str(),"room",data.bytes,n) && n==bridgePayload+auth &&
           data.bytes[0]==autoKind);
    reset();
    for(bool optOut:{false,true}){
        setBridgeOnly(optOut);
        assert(joinRoom(link.c_str(),true) && pending && pending->bootstrap);
        assert(!pending->agent && !pending->remote[0] && !pending->established && !publicRoute());
        assert(pending->relayOnly==optOut && pending->paths.eligible==!optOut);
        assert(pending->bridge && bool(pending->bridge->nonce[0]&0x80)==optOut);
        reset();
    }
    setBridgeOnly(false);
    std::puts("PASS address-free bootstrap and per-guest privacy preference");
}
static void candidatePrivacy(){
    using namespace NexoLan::Ice;
    const char *description=
        "a=ice-ufrag:brg1\r\na=ice-pwd:0000000000000000000000\r\n"
        "a=candidate:1 1 UDP 1 10.1.2.3 3111 typ host\r\n"
        "a=candidate:2 1 UDP 1 172.16.0.2 3111 typ host\r\n"
        "a=candidate:3 1 UDP 1 fd12::1 3111 typ host\r\n"
        "a=candidate:4 1 UDP 1 100.64.5.1 3111 typ host\r\n"
        "a=candidate:5 1 UDP 1 1.1.1.1 3111 typ host\r\n"
        "a=candidate:6 1 UDP 1 8.8.8.8 4312 typ srflx\r\n"
        "a=candidate:7 1 UDP 1 2606:4700::12ff:fe56:7890 3111 typ host\r\n"
        "a=candidate:8 1 UDP 1 2606:4700::1111 3111 typ host\r\n";
    Secret key{1};Byte id[12]{4};Code data;unsigned len=0;
    for(bool offer:{true,false})for(bool limited:{true,false}){
        assert(encode(description,offer,id,key,data.bytes,len,limited));
        char sdp[JUICE_MAX_SDP_STRING_LEN]{};
        assert(decode(data.bytes,len,offer,id,key,sdp));
        assert(std::strstr(sdp,"8.8.8.8 4312") && std::strstr(sdp,"2606:4700::1111 "));
        assert(!std::strstr(sdp,"100.64.5.1"));
        if(limited)assert(data.bytes[2]==2 && !std::strstr(sdp,"1.1.1.1") &&
            !std::strstr(sdp,"fd12:") && !std::strstr(sdp,"10.1.") && !std::strstr(sdp,"ff:fe"));
        else assert(std::strstr(sdp,"10.1.") && std::strstr(sdp,"172.16."));
    }
    std::puts("PASS minimum Internet candidates, public IPv4/IPv6, private LAN fallback");
}
static void invitationContract(){
    using namespace NexoLan::Ice;
    const Secret fixture{9,2,17};
    Secret plain{};
    char first[maxCode]{},other[maxCode]{};
    assert(linkText("room",fixture.data(),32,first) && linkText("room",fixture.data(),32,other));
    std::string url(first), second(other);
    const auto mark=url.find('#');
    assert(mark!=url.npos && mark==second.find('#') && url.size()-mark==44);
    assert(url.substr(0,mark)!=second.substr(0,mark) && url.substr(mark)!=second.substr(mark));
    DWORD n=32;
    assert(parseLink(first,"room",plain.data(),n) && n==32 && plain==fixture);
    n=31;
    assert(!parseLink(first,"room",plain.data(),n) && n==31);
    auto rejectRoom=[&](std::string text){
        DWORD size=32;
        plain.fill(0);
        assert(!parseLink(text.c_str(),"room",plain.data(),size) && plain==Secret{});
        assert(!joinRoom(text.c_str(),false) && !pending && !sharedGuest() && !active());
    };
    const auto tail=url.substr(sizeof(NexoVersion::scheme)-1);
    for(auto prefix:{"nexo://","nexo-bo1-1.3.11://","nexo-bo1-1.3.12://","nexo-bo1-1.3.13://","nexo-bo1-1.4.0://","nexo-bo1-1.4.1://","nexo-bo1-1.4.2://","nexo-bo1-1.4.3://"}){
        rejectRoom(prefix+tail);
        assert(linkIssue()==LinkIssue::Version);
    }
    rejectRoom(url.substr(0,mark));
    rejectRoom(url.substr(0,mark)+second.substr(mark));
    rejectRoom(url+"=");
    rejectRoom(url.substr(0,url.size()-1));
    rejectRoom(std::string(url).replace(sizeof(NexoVersion::scheme)-1,2,NexoLan::zombies?"mp":"zm"));
    std::string redirected=url;
    redirected.replace(url.find("/room/"),6,"/guest/");
    DWORD size=32;
    assert(!parseLink(redirected.c_str(),"guest",plain.data(),size));
    for(size_t index:{mark-1,mark-8,mark+1,mark+25}){
        auto damaged=url;
        damaged[index]=damaged[index]=='A'?'B':'A';
        rejectRoom(damaged);
    }
    Gate fifo;
    for(unsigned i=0;i<48;i++){auto &r=fifo.at(fifo.size++);r.host[0]=char(i);}
    for(unsigned i=0;i<80;i++){
        auto next=fifo.pop();
        assert(next.host[0]==char(i));
        auto &r=fifo.at(fifo.size++);r.host[0]=char(i+48);
    }
    for(int i=0;i<48;++i)assert(fifo.budget.take(1));
    assert(!fifo.budget.take(1) && fifo.budget.take(17));
    std::puts("PASS exact release, fresh envelope, mode, role, truncation, matching fragment, FIFO and refill");
}
int main(){
    using namespace NexoLan::Ice;
    using namespace NexoLan::Ice::Paths;
    constexpr Time epoch=0x100000000ULL+100;
    ReceiveBudget<768,128> udp,alternate;
    for(unsigned i=0;i<128;++i)assert(udp.allow(epoch));
    assert(!udp.allow(epoch) && alternate.allow(epoch));
    assert(!udp.allow(epoch+1) && udp.allow(epoch+2));
    assert(!udp.allow(epoch+1) && udp.allow(epoch+1000,128));
    for(unsigned i=1;i<=500;++i)assert(udp.allow(epoch+1000+i*4,3));

    ReceiveQueue q;
    unsigned char record[wireSize]{},large[maxWire]{};
    cidRecord(record);
    cidRecord(large);
    unsigned char legacy[wireSize]={23,0xfe,0xfd,0,1};
    legacy[12]=wireSize-13;
    q.push(legacy,wireSize,Primary,false,0);
    q.push(legacy,wireSize,Primary,true,0);
    q.push(record,12,Primary,false,0);
    q.push(large,maxWire+1,Web,false,0);
    q.push(record,wireSize,None,false,0);
    q.push(record,wireSize-1,Alternate,true,0);
    assert(!q.pop());
    for(unsigned i=0;i<24;++i)q.push(record,wireSize,Path((i+2)%Paths::count),false,i);
    for(unsigned i=0;i<24;++i)assert(q.pop()->received==i);
    assert(!q.pop());
    for(unsigned i=0;i<1000;++i)q.push(record,wireSize,Primary,false,i);
    assert(q.used==64 && q.pop()->received==936);
    q.push(large,maxWire,Web,false,1001);
    q.push(record,wireSize,Alternate,true,1002);
    for(unsigned i=0;i<1000;++i)q.push(record,wireSize,Primary,false,1003+i);
    assert(q.used==64);
    auto *a=q.pop();
    assert(a->path==Alternate && a->control && a->received==1002);
    auto *b=q.pop();
    assert(b->path==Web && b->size==int(maxWire) && !std::memcmp(b->storage(),large,maxWire));
    while(q.pop()){}
    for(unsigned i=0;i<100;++i)q.push(record,wireSize,Web,true,i);
    assert(q.used==8);
    while(q.pop()){}
    assert(q.lanes[Web].signals==0);
    unsigned char hello[120]{};
    hello[8]=NexoLan::seats;
    for(auto previous:{"T5P1NXD2","T5P1NXD3","T5P1NXJ3","T5P1NXD4","T5P1NXJ4"}){
        std::memcpy(hello,previous,8);
        for(auto release:{0x01030c00u,NexoVersion::release}){
            NexoLan::putRoomInt(hello+52,release);
            q.push(hello,sizeof hello,Primary,false,0);
            assert(!q.used);
        }
    }
    std::memcpy(hello,NexoVersion::hello,8);
    hello[8]=NexoLan::limit(!NexoLan::zombies);
    q.push(hello,sizeof hello,Primary,false,0);
    assert(!q.used);
    hello[8]=NexoLan::seats;
    for(auto wrong:{0u,0x01030c00u,0x01040200u,NexoVersion::release-256u,NexoVersion::release+256u}){
        NexoLan::putRoomInt(hello+52,wrong);
        q.push(hello,sizeof hello,Primary,false,0);
        assert(!q.used);
    }
    NexoLan::putRoomInt(hello+52,NexoVersion::release);
    q.push(hello,sizeof hello,Primary,false,0);
    std::memcpy(hello,NexoVersion::exchange,8);
    q.push(hello,sizeof hello,Alternate,false,1);
    assert(q.used==2 && q.pop()->path==Primary && q.pop()->path==Alternate);
    candidatePrivacy();
    invitationContract();
    bridgeIngress();
    sharedJoin();
    privateJoin();
    automaticJoin();
    std::puts("PASS P2P receive budgets, shared capacity, route fairness, order and confirmed guest transport");
}
