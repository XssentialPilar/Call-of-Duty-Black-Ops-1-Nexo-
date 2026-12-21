#include "../../engine/overlay/src/client/bo1_lan_protocol.h"
#include "../../engine/overlay/src/client/bo1_p2p.h"
#include <cassert>
#include <cstring>
#include <cstdio>
#if defined(_WIN32) && defined(NEXO_LAN_NATIVE_TEST)
// Optional standalone Win32 integration test. Include the transport in this
// translation unit so socket lifetime can be checked without an engine ABI.
#include "../../engine/overlay/src/client/bo1_lan.cpp"
#pragma comment(lib,"Ws2_32.lib")
#pragma comment(lib,"Iphlpapi.lib")
SOCKET ip_socket=INVALID_SOCKET;
static void checkRoomTransport(NexoLan::Server hostRow){
    using namespace NexoLan;
    // Both sockets bind only to this machine, on OS-assigned ports. Use
    // the same game socket for queries and replies, never the beacon socket.
    const uint32_t ip=links.front().ip;
    const unsigned char bytes[]={static_cast<unsigned char>(ip>>24),static_cast<unsigned char>(ip>>16),
        static_cast<unsigned char>(ip>>8),static_cast<unsigned char>(ip)};
    auto bound=[&](SOCKET sock){
        sockaddr_in sa{};
        sa.sin_family=AF_INET;sa.sin_addr.s_addr=htonl(ip);
        assert(bind(sock,reinterpret_cast<sockaddr*>(&sa),sizeof sa)==0);
        int len=sizeof sa;
        assert(getsockname(sock,reinterpret_cast<sockaddr*>(&sa),&len)==0);
        return Endpoint{ip,ntohs(sa.sin_port)};
    };
    const Endpoint self=bound(ip_socket);
    const SOCKET other=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
    assert(other!=INVALID_SOCKET);
    const auto peer=bound(other);
    DWORD timeout=1200;
    assert(!setsockopt(other,SOL_SOCKET,SO_RCVTIMEO,reinterpret_cast<const char*>(&timeout),sizeof timeout));
    auto receive=[&](){
        RoomPacket pkt{};
        sockaddr_in from{};
        int len=sizeof from;
        int n=recvfrom(other,reinterpret_cast<char*>(pkt.data()),int(pkt.size()),0,
                       reinterpret_cast<sockaddr*>(&from),&len);
        assert(n==int(pkt.size()) && ntohl(from.sin_addr.s_addr)==ip && ntohs(from.sin_port)==self.port);
        return pkt;
    };
    hostRow.address=self;
    RoomInfo roster{};
    roster.server=hostRow;
    std::strcpy(roster.players[0].name,"Test");
    auto ask=roomRequest(self,31,zombies);
    for(int i=0;i<4;i++)assert(roomPacket(bytes,peer.port,ask.data(),int(ask.size())));
    assert(inbox.count==1); // coalesce duplicates
    publish(&hostRow,&roster);
    auto packet=receive();
    RoomInfo decoded{};
    bool closed=false;
    assert(readRoomResponse(packet.data(),packet.size(),zombies,self,31,decoded,closed) && closed);
    assert(!decoded.session && !decoded.server.players && !decoded.players[0].name[0]);
    setJoinInProgress(true);
    assert(roomPacket(bytes,peer.port,ask.data(),int(ask.size())));
    publish(&hostRow,&roster);
    packet=receive();
    assert(readRoomResponse(packet.data(),packet.size(),zombies,self,31,decoded,closed) && !closed);
    assert(decoded.session==roomSession && decoded.inProgress && !std::strcmp(decoded.players[0].name,"Test"));
    assert(!listed && channel==INVALID_SOCKET && !servers().count);
    stop();
    listening=true; // Discovery intentionally unavailable for the IP-only path.
    assert(requestRoom(peer) && roomPending(peer) && !roomClosed(peer) && !roomInfo(peer));
    auto pending=receive();
    Endpoint target{};
    assert(readRoomRequest(pending.data(),pending.size(),zombies,target) && target==peer);
    auto ticket=getRoomInt(pending.data()+12);
    decoded.server.address=peer;
    assert(roomResponse(decoded,ticket,zombies,packet));
    assert(roomPacket(bytes,self.port,packet.data(),int(packet.size())) && !inbox.ready);
    assert(roomPacket(bytes,peer.port,packet.data(),int(packet.size())) && inbox.ready);
    pollRoom(GetTickCount());
    assert(!roomPending(peer) && roomInfo(peer) && roomInfo(peer)->session==decoded.session);
    assert(!servers().count && channel==INVALID_SOCKET);
    probe.sent=GetTickCount()-roomRefreshMs;
    pollRoom(GetTickCount());
    pending=receive();
    const auto renewed=getRoomInt(pending.data()+12);
    assert(renewed!=ticket);
    assert(roomPacket(bytes,peer.port,packet.data(),int(packet.size())) && !inbox.ready);
    packet=roomMessage(RoomType::Closed,renewed,zombies);
    assert(roomPacket(bytes,peer.port,packet.data(),int(packet.size())));
    pollRoom(GetTickCount());
    assert(roomClosed(peer) && !roomPending(peer) && !roomInfo(peer));
    probe.view.server.seen=GetTickCount()-expireMs;
    pollRoom(GetTickCount());
    assert(!roomClosed(peer) && !roomPending(peer) && !roomInfo(peer));
    assert(requestRoom(peer));
    receive();
    probe.since=GetTickCount()-roomWaitMs;
    pollRoom(GetTickCount());
    assert(!roomClosed(peer) && !roomPending(peer) && !roomInfo(peer));
    closeList();
    assert(!requestRoom(peer));
    // Simulate lost end-of-map datagrams. A closed room, active host,
    // unrelated port or old correlation ID must not force a return.
    assert(!pollHostReturn(peer));
    pending=receive();
    ticket=getRoomInt(pending.data()+12);
    assert(roomResponse(decoded,ticket,zombies,packet));
    assert(roomPacket(bytes,peer.port,packet.data(),int(packet.size())));
    assert(!pollHostReturn(peer));
    probe.sent=GetTickCount()-roomRefreshMs;
    assert(!pollHostReturn(peer));
    pending=receive();
    const auto next=getRoomInt(pending.data()+12);
    assert(next!=ticket);
    packet=roomMessage(RoomType::Closed,next,zombies);
    assert(roomPacket(bytes,peer.port,packet.data(),int(packet.size())));
    assert(!pollHostReturn(peer));
    probe.sent=GetTickCount()-roomRefreshMs;
    assert(!pollHostReturn(peer));
    pending=receive();
    decoded.inProgress=false;
    decoded.inLobby=true;
    assert(roomResponse(decoded,ticket,zombies,packet));
    assert(roomPacket(bytes,peer.port,packet.data(),int(packet.size())) && !pollHostReturn(peer));
    assert(roomResponse(decoded,getRoomInt(pending.data()+12),zombies,packet));
    assert(roomPacket(bytes,self.port,packet.data(),int(packet.size())) && !pollHostReturn(peer));
    assert(roomPacket(bytes,peer.port,packet.data(),int(packet.size())) && pollHostReturn(peer));
    assert(!listening && channel==INVALID_SOCKET);
    cancelRoom();
    assert(roomPacket(bytes,peer.port,packet.data(),int(packet.size())) && !inbox.ready);
    std::puts("Only a fresh host lobby reply triggers return OK");
    closesocket(other);
    std::puts("Private room unicast, closed admission, refresh, stale reply and legacy timeout OK");
}
static void checkPrivateHost(){
    using namespace NexoLan;
    WSADATA wsa{};
    assert(WSAStartup(MAKEWORD(2,2),&wsa)==0);
    ip_socket=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
    assert(ip_socket!=INVALID_SOCKET && reserveGameBuffer()>=256*1024);
    if(prepare()){
        setListed(false);
        activate();
        assert(hosting() && !listed && channel==INVALID_SOCKET);
        assert(accepting() && !inProgress());
        setJoinInProgress(false);
        assert(accepting()); // Admission is open during setup.
        markInProgress();
        assert(inProgress() && !accepting());
        setJoinInProgress(true);
        assert(accepting() && !listed);
        setJoinInProgress(false);
        const unsigned char external[4]={8,8,8,8};
        assert(!allow(external));
        Server s={{0,3074},"Test","mp_nuked","tdm",1};
        if(zombies){std::strcpy(s.map,"zombie_theater");std::strcpy(s.mode,"zom");}
        dirty.store(true);
        checked=GetTickCount()-period;
        publish(&s);
        assert(hosting() && !dirty.load() && channel==INVALID_SOCKET);
        checkRoomTransport(s);
        stop();
        assert(accepting() && !inProgress());
        assert(!hosting() && listed && !interfaces && !notifications);
        std::puts("Private host active without advertising socket; filters and cleanup OK");
    }else std::puts("SKIP private host: no eligible local adapter");
    closesocket(ip_socket);
    ip_socket=INVALID_SOCKET;
    WSACleanup();
}
#endif
using namespace NexoLan;
int main() {
    Ice::JoinClock timer{};
    const unsigned start=0xfffff000u; // Tick count wraps during the join.
    timer.start(start);
    assert(timer.remaining(start)==30000u);
    timer.waitForInput(start+3000u);
    timer.waitForInput(start+5000u);
    assert(timer.remaining(start+95000u)==27000u);
    timer.resume(start+95000u);
    timer.resume(start+96000u);
    assert(timer.elapsed(start+100000u)==8000u);
    assert(timer.remaining(start+121999u)==1u && timer.remaining(start+122000u)==0u);
    assert(!timer.retry(start+121999u));
    assert(timer.retry(start+122000u) && timer.retrying);
    assert(timer.remaining(start+122000u)==90000u);
    assert(!timer.retry(start+125000u));
    assert(timer.remaining(start+211999u)==1u);
    assert(timer.remaining(start+212000u)==0u && !timer.retry(start+212000u));
    timer.start(10u);
    assert(!timer.retrying);
    assert(timer.remaining(11u)==29999u);
    std::puts("Shared join deadline, input pauses, retry and tick wrap OK");
#if defined(_WIN32) && defined(NEXO_LAN_NATIVE_TEST)
    checkPrivateHost();
#endif
    for(auto name:{"A","AB","Nexo.2","Player One","Diego-P_123456789012"})assert(validName(name));
    for(auto bad:{""," ","  A","A ","A  B","---","^7RED","a;quit","a\\b","a\n","012345678901234567890"})
        assert(!validName(bad));
    assert(!validName(nullptr));
    const Link ethernet{0xc0a80102,0xffffff00};
    for(auto radio:{0xc0a80104u,0xc0a80105u,0xc0a80106u}){
        Link wireless{radio,ethernet.mask};
        assert(ethernet.accepts(wireless.ip) && wireless.accepts(ethernet.ip));
        assert(!wireless.accepts(0xc0a80203));
    }
    for(uint32_t hz=24;hz<=1000;++hz){
        CommandClock clock;
        uint32_t sent=0;
        for(uint32_t frame=0;frame<hz*10;++frame){
            const uint32_t now=0xfffff000u+frame*1000/hz;
            if(clock.due(now))++sent;
            assert(!clock.due(now));
        }
        assert(sent==(hz>250?250:hz)*10);
        assert(clock.due(100000) && !clock.due(100001));
    }
    // A stalled frame must never produce a burst of deferred commands.
    CommandClock jitter;
    assert(jitter.due(0xfffffffeu));
    assert(!jitter.due(0u) && jitter.due(2u));
    assert(jitter.due(9u) && !jitter.due(10u) && jitter.due(11u));
    assert(jitter.due(1011u) && !jitter.due(1014u) && jitter.due(1015u));
    Endpoint dest;
    assert(parse("192.168.1.9",dest) && dest.port==3074);
    assert(parse("10.1.2.3:65535",dest) && dest.ip==0x0a010203 && dest.port==65535);
    char text[32];dest.format(text);
    assert(!std::strcmp(text,"10.1.2.3:65535"));
    assert(parse("172.16.1.1:1",dest) && parse("172.31.1.1",dest) && parse("169.254.3.4",dest));
    for(auto bad:{"","1.2.3.4","172.32.0.1","172.15.3.4","127.0.0.1","10.0.0.256",
        "10.0.0.1:0","10.0.0.1:65536","10.1.2","10.0.0.1:","10.0.0.1;quit","10.0.0.1:2\n","10..0.1"})
        assert(!parse(bad,dest));
    Link subnet{0xc0a8010a,0xffffff00};
    assert(subnet.accepts(0xc0a801f0) && !subnet.accepts(0xc0a8020a));
    assert(!subnet.accepts(0xc0a80100) && !subnet.accepts(0xc0a801ff));
    assert(!Link{}.accepts(0x0a010101));
    const Link pointToPoint{0x0a000000u,0xfffffffeu,8};
    assert(pointToPoint.accepts(0x0a000001u) && !pointToPoint.accepts(0x0a000002u));
    Link reassigned=pointToPoint;
    reassigned.index=17;
    assert(!(reassigned==pointToPoint));
    for(bool zm:{false,true}) {
        const int maximum=zm?4:18;
        Server s={{0xc0a80101,3078},"Host-1","mp_nuked","tdm",1};
        if(zm){std::strcpy(s.map,"zombie_theater");std::strcpy(s.mode,"zom");}
        Server row{};
        for(int n=0;n<=maximum+1;n++){
            s.players=n;
            auto pkt=encode(s,zm);
            assert(decode(pkt.data(),pkt.size(),0xc0a80102,zm,row)==(n>=1 && n<=maximum));
            assert(!decode(pkt.data(),pkt.size(),s.address.ip,!zm,row));
        }
        assert(row.address.ip==0xc0a80102 && row.address.port==3078 && row.players==maximum);
        s.players=1;
        auto pkt=encode(s,zm);
        auto previous=pkt;
        previous[4]=1;
        assert(!decode(previous.data(),previous.size(),s.address.ip,zm,row));
        auto invalid=pkt;
        for(int i=12;i<33;i++)invalid[i]='A';
        assert(!decode(invalid.data(),invalid.size(),s.address.ip,zm,row));
        for(size_t i=0;i<130;i++)if(i!=pkt.size())assert(!decode(pkt.data(),i,s.address.ip,zm,row));
        assert(!decode(pkt.data(),pkt.size(),0x08080808,zm,row));
        for(int i:{0,1,2,3,4,5,6,7,10,11,12,36,37,68,69,84}){
            auto other=pkt;other[i]=255;
            assert(!decode(other.data(),other.size(),s.address.ip,zm,row));
        }
        List list;
        const uint32_t start=0xfffffe00;
        for(int i=0;i<maxRows+2;i++){
            s.address.port=3074+i;
            list.update(s,start);
        }
        assert(list.count==maxRows && list.find(s.address)<0);
        s.address.port=3074;
        const Server chosen=list.rows[0];
        s.players=maximum;
        list.update(s,start+1);
        assert(list.count==maxRows && list.rows[0].players==maximum);
        assert(list.current(chosen,start+expireMs)==&list.rows[0]);
        assert(!list.current(chosen,start+expireMs+1));
        Server stale=chosen;
        stale.map[3]='x';
        assert(!list.current(stale,start+1));
        stale=chosen;stale.name[0]='T';
        assert(!list.current(stale,start+1));
        list.prune(start+expireMs);
        assert(list.count==1 && list.find(s.address)==0);
        list.prune(start+expireMs+1);
        assert(!list.count);
        const uint32_t now=start+expireMs+2;
        list.update(s,now);
        assert(!list.current(chosen,now)); // Same endpoint reappeared after expiry.
        const Server resumed=list.rows[0];
        list.update(stale,now+1);
        list.update(s,now+2);
        assert(!list.current(resumed,now+2)); // Name changed and reverted.
        const Server beforeGap=list.rows[0];
        list.update(s,now+2+expireMs);
        assert(!list.current(beforeGap,now+2+expireMs)); // No intervening prune.
        List mixed;
        Server wireless=s;
        wireless.address.ip=0xc0a8020au;
        mixed.update(wireless,now);
        mixed.update(s,now);
        const auto wifiPick=mixed.rows[0], lanPick=mixed.rows[1];
        mixed.keepReachable(std::array<Link,1>{ethernet});
        assert(mixed.count==1 && mixed.current(lanPick,now)==&mixed.rows[0]);
        assert(!mixed.current(wifiPick,now));
        mixed.update(wireless,now+1);
        assert(!mixed.current(wifiPick,now+1));
        mixed.keepReachable(std::array<Link,0>{});
        assert(!mixed.count);
        const auto beacon=encode(lanPick,zm);
        assert(decode(beacon.data(),beacon.size(),s.address.ip,zm,row));
        assert(!row.generation && !row.seen);
        RoomInfo view{};
        view.server=s;
        view.server.players=maximum;
        view.session=0x214f0081u;
        for(int i=0;i<maximum;++i){
            std::snprintf(view.players[i].name,sizeof view.players[i].name,"Player %d",i+1);
            view.players[i].rank=zm?0:50-i;
            view.players[i].loading=i%2!=0;
        }
        RoomPacket details{};
        const auto query=roomRequest(s.address,123,zm);
        Endpoint recipient{};
        assert(readRoomRequest(query.data(),query.size(),zm,recipient) && recipient==s.address);
        assert(!readRoomRequest(query.data(),query.size(),!zm,recipient));
        auto dirtyQuery=query;dirtyQuery.back()=1;
        assert(!readRoomRequest(dirtyQuery.data(),dirtyQuery.size(),zm,recipient));
        RoomInfo received{};
        bool closed=true;
        view.inLobby=true;
        view.inProgress=true;
        assert(!roomResponse(view,123,zm,details));
        view.inProgress=false;
        assert(roomResponse(view,123,zm,details));
        assert(readRoomResponse(details.data(),details.size(),zm,s.address,123,received,closed));
        assert(received.inLobby && !closed && !received.inProgress);
        view.inLobby=false;
        for(bool started:{false,true}){
            view.inProgress=started;
            assert(roomResponse(view,123,zm,details));
            assert(readRoomResponse(details.data(),details.size(),zm,s.address,123,received,closed));
            assert(!closed && !received.inLobby && received.session==view.session && received.inProgress==started);
            assert(received.server.players==maximum && received.server.sameMatch(view.server));
            for(int i=0;i<maximum;++i){
                assert(!std::strcmp(received.players[i].name,view.players[i].name));
                assert(received.players[i].rank==view.players[i].rank);
                assert(received.players[i].loading==view.players[i].loading);
            }
        }
        auto badReply=[&](const RoomPacket &bad){
            return !readRoomResponse(bad.data(),bad.size(),zm,s.address,123,received,closed);
        };
        assert(badReply(query));
        for(size_t n=0;n<details.size();++n)
            assert(!readRoomResponse(details.data(),n,zm,s.address,123,received,closed));
        for(size_t n:std::array<size_t,10>{0,4,8,9,10,11,12,roomBase,roomBase+85,roomBase+85+maxName+1}){
            auto corrupt=details;
            corrupt[n]=255;
            assert(badReply(corrupt));
        }
        auto noSession=details;
        putRoomInt(noSession.data()+16,0);
        assert(badReply(noSession));
        assert(!readRoomResponse(details.data(),details.size(),!zm,s.address,123,received,closed));
        assert(!readRoomResponse(details.data(),details.size(),zm,s.address,124,received,closed));
        assert(!readRoomResponse(details.data(),details.size(),zm,{s.address.ip,s.address.port+1},123,received,closed));
        assert(!readRoomResponse(details.data(),details.size(),zm,{0x08080808u,s.address.port},123,received,closed));
        view.server.players=1;
        assert(roomResponse(view,123,zm,details));
        details.back()=1;
        assert(badReply(details)); // unused slots never leak stale data
        view.players[0].rank=zm?1:51;
        assert(!roomResponse(view,123,zm,details));
        view.players[0].rank=0;
        std::strcpy(view.players[0].name,"Bad;name");
        assert(!roomResponse(view,123,zm,details));
        // An end-of-session control is never a roster reply or a query.
        for(auto kind:{RoomType::Ended,RoomType::Left}){
            auto end=roomMessage(kind,123,zm);
            Endpoint dest{};
            assert(roomHeader(end.data(),end.size(),zm) && badReply(end));
            assert(!readRoomRequest(end.data(),end.size(),zm,dest));
            assert(!roomHeader(end.data(),end.size(),!zm));
        }
        details=roomMessage(RoomType::Closed,123,zm);
        assert(readRoomResponse(details.data(),details.size(),zm,s.address,123,received,closed) && closed);
        details[16]=1;
        assert(badReply(details));
    }
    std::puts("LAN protocol, address rules, limits, timing, link changes and selection expiry OK");
}
