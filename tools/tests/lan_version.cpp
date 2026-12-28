#include "../../engine/overlay/src/client/bo1_lan_cards_protocol.h"
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace NexoLan;
namespace P=Cards::Protocol;

// No sockets or game assets. Exercise both directions of the LAN control
// protocol independently of the transport's own release check.
static void checkRoom(bool zm,Endpoint peer){
    constexpr unsigned ticket=43;
    const bool viaIce=virtualPeer(peer.ip);
    RoomInfo host{};
    host.session=123;
    host.server={peer,"Test","mp_nuked","tdm",limit(zm)};
    if(zm){
        std::strcpy(host.server.map,"zombie_theater");
        std::strcpy(host.server.mode,"zom");
    }
    for(int i=0;i<limit(zm);++i){
        std::snprintf(host.players[i].name,sizeof host.players[i].name,"Player %d",i+1);
        host.players[i].loading=i%2!=0;
    }

    const auto beacon=encode(host.server,zm);
    Server row{};
    assert(decode(beacon.data(),beacon.size(),peer.ip,zm,row,viaIce));
    assert(row.sameMatch(host.server));
    auto query=roomRequest(peer,ticket,zm);
    if(viaIce)std::memcpy(query.data()+24,"Guest",5);
    Endpoint target{};
    char alias[maxName+1]{};
    assert(readRoomRequest(query.data(),query.size(),zm,target,alias) && target==peer);
    assert(!std::strcmp(alias,viaIce?"Guest":""));

    // Pre-version envelopes used an 85-byte announcement and a 501-byte
    // room frame. Neither their original nor zero-extended forms qualify.
    auto oldBeacon=beacon;
    oldBeacon[4]=2;
    putRoomInt(oldBeacon.data()+beaconReleaseOffset,0);
    assert(!decode(oldBeacon.data(),85,peer.ip,zm,row,viaIce));
    assert(!decode(oldBeacon.data(),oldBeacon.size(),peer.ip,zm,row,viaIce));
    auto oldQuery=query;
    oldQuery[8]=1;
    putRoomInt(oldQuery.data()+roomReleaseOffset,0);
    assert(!readRoomRequest(oldQuery.data(),501,zm,target,alias));
    assert(!readRoomRequest(oldQuery.data(),oldQuery.size(),zm,target,alias));

    for(uint32_t version:{0u,NexoVersion::release-0x100u,NexoVersion::release+0x100u,
                          NexoVersion::release^1u,NexoVersion::release^0x10000u,
                          NexoVersion::release^0x1000000u}){
        auto foreign=beacon;
        putRoomInt(foreign.data()+beaconReleaseOffset,version);
        row={};
        assert(!decode(foreign.data(),foreign.size(),peer.ip,zm,row,viaIce) && !row.address.port);
        auto bad=query;
        putRoomInt(bad.data()+roomReleaseOffset,version);
        target={};alias[0]=0;
        assert(!readRoomRequest(bad.data(),bad.size(),zm,target,alias) && !target.port && !alias[0]);

        for(auto kind:{RoomType::Lobby,RoomType::Waiting,RoomType::Playing}){
            host.inLobby=kind==RoomType::Lobby;
            host.inProgress=kind==RoomType::Playing;
            RoomPacket reply{};
            assert(roomResponse(host,ticket,zm,reply));
            RoomInfo out{};
            bool closed=true;
            for(size_t offset:{roomReleaseOffset,roomBase+beaconReleaseOffset}){
                bad=reply;
                putRoomInt(bad.data()+offset,version);
                assert(!readRoomResponse(bad.data(),bad.size(),zm,peer,ticket,out,closed));
                assert(!out.session && closed);
            }
            assert(readRoomResponse(reply.data(),reply.size(),zm,peer,ticket,out,closed));
            assert(!closed && out.session==host.session && out.server.players==limit(zm));
            assert(out.inLobby==host.inLobby && out.inProgress==host.inProgress);
            assert(out.players[limit(zm)-1].loading);
        }
        for(auto kind:{RoomType::Closed,RoomType::Ended,RoomType::Left}){
            auto control=roomMessage(kind,ticket,zm);
            assert(roomHeader(control.data(),control.size(),zm));
            putRoomInt(control.data()+roomReleaseOffset,version);
            assert(!roomHeader(control.data(),control.size(),zm));
        }
    }
    // The trailer is not padding. Bytes directly before it still are.
    query[roomReleaseOffset-1]=1;
    assert(!readRoomRequest(query.data(),query.size(),zm,target,alias));
    auto shut=roomMessage(RoomType::Closed,ticket,zm);
    shut[roomReleaseOffset-1]=1;
    bool closed=false;
    RoomInfo received{};
    assert(!readRoomResponse(shut.data(),shut.size(),zm,peer,ticket,received,closed) && !closed);
}

static void checkCards(){
    P::Catalog host{},guest{};
    host.version=8;
    host.count=limit(false);
    for(int i=0;i<host.count;++i)std::snprintf(host.rows[i].name,sizeof host.rows[i].name,"Test %d",i);
    RoomPacket packet{};
    host.encode(packet,1,0);
    P::Receiver receiver{};
    assert(P::control(packet.data(),int(packet.size())));
    receiver.receive(packet.data(),guest,1000);
    assert(guest.version==host.version && guest.count==host.count && receiver.own==1);
    for(auto kind:{P::directory,P::request,P::image}){
        packet=roomMessage(kind,1,false);
        assert(P::control(packet.data(),int(packet.size())));
        putRoomInt(packet.data()+roomReleaseOffset,NexoVersion::release-0x100u);
        assert(!P::control(packet.data(),int(packet.size())));
    }
}
int main(){
    for(bool zm:{false,true}){
        checkRoom(zm,{0xc0a80101u,3074});
        checkRoom(zm,{0xc0000201u,3074});
    }
    checkCards();
    std::puts("PASS exact LAN release on MP/ZM discovery, IP, rosters, game states, shared controls and cards");
}
