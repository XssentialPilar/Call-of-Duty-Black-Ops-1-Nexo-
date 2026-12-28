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
    established(remote);
    assert(!peers[1]->paths.account && !peers[1]->paths.created);
    assert(routesInUse().web==1 && routesInUse().turn==0 && routesInUse().direct==0);
    Byte record[32]={23,0xfe,0xfd};
    assert(!peers[1]->sendOn(Paths::Primary,record,32,1,false));
    assert(!peers[1]->sendOn(Paths::Alternate,record,32,1,false));
    assert(send(remote,record,sizeof record));
    while(!hostPipe->out.empty())deliver(*hostPipe,*guestPipe,false);
    pollGuestBridge(*guest);
    const auto *packet=guest->incoming.pop();
    assert(packet && packet->path==Paths::Web && packet->size==sizeof record);
    hostPipe->online=false;
    assert(!roomCode() && !renewRoom() && !send(remote,record,sizeof record));
    hostPipe->online=true;
    assert(setUnlimited(true) && renewRoom() && roomCode() && url!=roomCode());
    assert(live(remote.ip) && !shared.listener->agent && !shared.discovery);
    url=roomCode();
    reset();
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
    std::puts("Bridge-only MP/ZM fixture PASS");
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
    for(auto prefix:{"nexo://","nexo-bo1-1.3.11://","nexo-bo1-1.3.13://"}){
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
    unsigned char record[maxWire]={23,0xfe,0xfd};
    record[12]=wireSize-13;
    q.push(record,12,Primary,false,0);
    q.push(record,maxWire+1,Web,false,0);
    q.push(record,wireSize,None,false,0);
    q.push(record,wireSize-1,Alternate,true,0);
    assert(!q.pop());
    for(unsigned i=0;i<24;++i)q.push(record,wireSize,Path((i+2)%Paths::count),false,i);
    for(unsigned i=0;i<24;++i)assert(q.pop()->received==i);
    assert(!q.pop());
    for(unsigned i=0;i<1000;++i)q.push(record,wireSize,Primary,false,i);
    assert(q.used==64 && q.pop()->received==936);
    q.push(record,maxWire,Web,false,1001);
    q.push(record,wireSize,Alternate,true,1002);
    for(unsigned i=0;i<1000;++i)q.push(record,wireSize,Primary,false,1003+i);
    assert(q.used==64);
    auto *a=q.pop();
    assert(a->path==Alternate && a->control && a->received==1002);
    auto *b=q.pop();
    assert(b->path==Web && b->size==int(maxWire) && !std::memcmp(b->storage(),record,maxWire));
    while(q.pop()){}
    for(unsigned i=0;i<100;++i)q.push(record,wireSize,Web,true,i);
    assert(q.used==8);
    while(q.pop()){}
    assert(q.lanes[Web].signals==0);
    unsigned char hello[120]{};
    std::memcpy(hello,"T5P1NXD2",8);
    q.push(hello,sizeof hello,Primary,false,0);
    assert(!q.used);
    std::memcpy(hello,NexoVersion::hello,8);
    for(auto wrong:{0u,NexoVersion::release-256u,NexoVersion::release+256u}){
        NexoLan::putRoomInt(hello+52,wrong);
        q.push(hello,sizeof hello,Primary,false,0);
        assert(!q.used);
    }
    NexoLan::putRoomInt(hello+52,NexoVersion::release);
    q.push(hello,sizeof hello,Primary,false,0);
    std::memcpy(hello,NexoVersion::exchange,8);
    q.push(hello,sizeof hello,Alternate,false,1);
    assert(q.used==2 && q.pop()->path==Primary && q.pop()->path==Alternate);
    invitationContract();
    bridgeIngress();
    sharedJoin();
    privateJoin();
    std::puts("PASS P2P receive budgets, shared capacity, route fairness, order and confirmed guest transport");
}
