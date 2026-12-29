#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <mutex>
#include <vector>
#include "bo1_lan.h"
#include "bo1_lan_timing.h"
#include "bo1_p2p.h"
#ifdef BO1_LOCAL_MODULES
#include "bo1_secure.h"
#include "bo1_return.h"
#include "bo1_guestid.h"
#endif

// Owned by win_net.cpp. Never replace or rebind the gameplay socket.
extern SOCKET ip_socket;
namespace NexoLan {
int reserveGameBuffer(){
    int current=0,len=sizeof current;
    if(ip_socket==INVALID_SOCKET ||
       getsockopt(ip_socket,SOL_SOCKET,SO_RCVBUF,(char*)&current,&len))return 0;
    const int desired=256*1024;
    if(current<desired && !setsockopt(ip_socket,SOL_SOCKET,SO_RCVBUF,(const char*)&desired,sizeof desired))
        getsockopt(ip_socket,SOL_SOCKET,SO_RCVBUF,(char*)&current,&len);
    return current;
}
namespace {
// QA must never select a player's real LAN match, even on this PC.
// Pair jobs share a separate, randomly allocated discovery port.
unsigned short browserPort(){
    if(!std::getenv("BO1_N4_QA") || !std::getenv("NEXO_QA_LAN"))return discoveryPort;
    const char *value=std::getenv("NEXO_QA_DISCOVERY");
    char *tail=nullptr;
    const long port=value?std::strtol(value,&tail,10):0;
    return (tail && !*tail && port>=49000 && port<65000)?static_cast<unsigned short>(port):49301;
}
using Links=std::vector<Link>;
Links links;
std::mutex linksLock;
std::atomic<bool> host{false};
std::atomic<bool> runningMatch{false}, lateJoin{true};
bool listening=false, listed=true, retryMembership=false;
std::vector<uint32_t> subscribed;
SOCKET channel=INVALID_SOCKET;
uint32_t checked=0,lastSent=0;
Timing::DiscoveryClock discovery;
HANDLE notifications=nullptr, interfaces=nullptr;
std::atomic<bool> dirty{false};
void CALLBACK changedAddress(void*,PMIB_UNICASTIPADDRESS_ROW,MIB_NOTIFICATION_TYPE){
    dirty.store(true);
}
void CALLBACK changedLink(void*,PMIB_IPINTERFACE_ROW row,MIB_NOTIFICATION_TYPE){
    if(!row || row->Family==AF_INET)dirty.store(true);
}
List list;
const char *notice="";
// Main thread owns the displayed roster. The shared client/server receive
// path only queues fixed-size, validated controls, never reads game clients.
struct RoomProbe {
    Endpoint peer{};
    uint32_t since=0,sent=0,ticket=0;
    bool answered=false,closed=false;
    Timing::LobbyRefresh lobbyRefresh;
    RoomInfo view{};
    bool fresh(uint32_t now)const{return answered && now-view.server.seen<expireMs;}
    bool active(uint32_t now)const{
        // ICE can finish before the host has loaded the map. Keep the
        // normal retry interval and freshness rules for an existing roster.
        if(answered)return fresh(now);
#ifdef BO1_LOCAL_MODULES
        if(virtualPeer(peer.ip) && Ice::sharedGuest() && !gameTransportOwned())
            return now-since<Ice::roomJoinMaxMs;
#endif
        return now-since<(virtualPeer(peer.ip)?90000u:roomWaitMs);
    }
};
struct RoomQuestion { Endpoint from{},to{}; uint32_t ticket=0,received=0; char alias[maxName+1]{}; };
struct RoomInbox {
    RoomQuestion questions[limit(false)]{};
    int count=0;
    Endpoint expected{};
    uint32_t ticket=0;
    bool ready=false,closed=false;
    RoomInfo result{};
};
std::mutex roomLock;
RoomInbox inbox;
// Only a wake-up hint. The complete message is always protected by roomLock.
std::atomic<bool> roomWork{false};
RoomProbe probe;
uint32_t roomSession=0;
uint32_t nextRoomId(){
    // Correlation only: each probe and each host activation has a new ID.
    static uint32_t serial=[](){
        LARGE_INTEGER ticks{};
        QueryPerformanceCounter(&ticks);
        return uint32_t(ticks.LowPart ^ ticks.HighPart ^ GetCurrentProcessId());
    }();
    if(!++serial)++serial;
    return serial;
}
void sendRoom(Endpoint peer,const RoomPacket &pkt){
#ifdef BO1_LOCAL_MODULES
    secureSend(peer,pkt.data(),pkt.size());
#else
    if(ip_socket==INVALID_SOCKET || !ip_socket)return;
    sockaddr_in dest{};
    dest.sin_family=AF_INET;
    dest.sin_addr.s_addr=htonl(peer.ip);
    dest.sin_port=htons(static_cast<unsigned short>(peer.port));
    sendto(ip_socket,reinterpret_cast<const char*>(pkt.data()),int(pkt.size()),0,
           reinterpret_cast<const sockaddr*>(&dest),sizeof dest);
#endif
}
bool localTarget(Endpoint to,Endpoint from){
#ifdef BO1_LOCAL_MODULES
    if(virtualPeer(from.ip))return to==Ice::host && from.port==Ice::host.port && Ice::live(from.ip);
#endif
    std::lock_guard<std::mutex> guard(linksLock);
    for(const auto &link:links)if(link.ip==to.ip && link.accepts(from.ip))return true;
    return false;
}
void resetRoomLocked(){
    probe={};
    inbox={};
    roomWork.store(false);
}
void pollRoom(uint32_t now){
    if(!probe.peer.port)return;
    if(!nearby(probe.peer.ip)){cancelRoom();return;}
    bool transmit=false;
    {
        std::lock_guard<std::mutex> guard(roomLock);
        // Main-thread stalls do not invalidate a reply that reached the
        // inbox within its window. Never renew the timestamp on display.
        if(inbox.ready)now=GetTickCount();
        if(!probe.active(inbox.ready?inbox.result.server.seen:now) ||
           (inbox.ready && now-inbox.result.server.seen>=expireMs)){
            resetRoomLocked();
            return;
        }
        if(inbox.ready){
#ifdef BO1_LOCAL_MODULES
            // Only a correlated, authenticated lobby reply can advance
            // confirmation. Never move the freshness or send timestamps.
            const bool first=!probe.answered || probe.view.session!=inbox.result.session;
            // Preserve the immediate first confirmation. Only accelerate
            // the follow-up once the frontend has accepted this lobby.
            probe.lobbyRefresh.received(Ice::sharedGuest() && !inbox.closed && inbox.result.inLobby &&
                                        (first || Lobby::guest()),first);
#endif
            probe.view=inbox.result;
            probe.closed=inbox.closed;
            probe.answered=true;
            inbox.ready=false;
            roomWork.store(false);
            probe.ticket=0;
        }
        bool quick=false;
#ifdef BO1_LOCAL_MODULES
        // Recover a lost first roster quickly, without increasing steady traffic.
        quick=!probe.answered && Ice::sharedGuest() && !gameTransportOwned() && now-probe.since<2000u;
#endif
        const auto next=Timing::interval(probe.answered,virtualPeer(probe.peer.ip),quick,probe.sent-probe.since);
        const auto elapsed=now-probe.sent;
        if((!probe.answered && !probe.ticket) || elapsed>=next || probe.lobbyRefresh.due(elapsed)){
            probe.lobbyRefresh.sent();
            probe.sent=now;
            if(!probe.ticket)probe.ticket=nextRoomId();
            inbox.expected=probe.peer;
            inbox.ticket=probe.ticket;
            transmit=true;
        }
    }
    if(transmit){
        auto request=roomRequest(probe.peer,probe.ticket,zombies);
#ifdef BO1_LOCAL_MODULES
        if(Ice::sharedGuest() && !gameTransportOwned() && validName(Lobby::nick))
            std::memcpy(request.data()+24,Lobby::nick,std::strlen(Lobby::nick));
#endif
        sendRoom(probe.peer,request);
    }
}
void answerRooms(const Server &server,const RoomInfo *room){
    RoomQuestion requests[limit(false)];
    int count=0;
    {
        std::lock_guard<std::mutex> guard(roomLock);
        count=inbox.count;
        std::copy_n(inbox.questions,count,requests);
        inbox.count=0;
        roomWork.store(false);
    }
    if(!count || !roomSession || !valid(server,zombies))return;
    // A packet can be queued after publish() recorded its frame time.
    const uint32_t now=GetTickCount();
    RoomInfo view{};
    if(room)view=*room;
    view.server=server;
    view.session=roomSession;
    view.inProgress=inProgress();
    for(int i=0;i<count;i++){
        const auto &q=requests[i];
        if(now-q.received>=roomWaitMs || !localTarget(q.to,q.from))continue;
        if(!virtualPeer(q.from.ip) && q.to.port!=server.address.port)continue;
        view.server.address=q.to;
        RoomPacket reply{};
        const bool closed=!accepting()
#ifdef BO1_LOCAL_MODULES
            && !Ice::inParty(q.from.ip)
#endif
            ;
        if(closed){sendRoom(q.from,roomMessage(RoomType::Closed,q.ticket,zombies));continue;}
        if(!room || !roomResponse(view,q.ticket,zombies,reply))continue;
#ifdef BO1_LOCAL_MODULES
        if(!secureReady(q.from) || !secureSend(q.from,reply.data(),reply.size()))continue;
        const bool shared=Lobby::host() && Ice::sharedHost() && virtualPeer(q.from.ip);
        if(shared && q.alias[0]){
            bool known=false;
            int free=-1;
            for(int j=Lobby::last.server.players;j<seats;++j){
                auto &v=Lobby::visitors[j];
                if(v.endpoint==q.from){known=true;break;}
                if(!v.endpoint.port && free<0)free=j;
            }
            if(!known && free>=0){
                RoomPlayer player{};
                char numbered[maxName+1]{};
                strcpy_s(player.name,GuestId::assigned(q.alias,free,numbered));
                Lobby::remember(free,q.from,player);
            }
        }
        Lobby::heard(q.from,now,shared?q.ticket:0);
#else
        sendRoom(q.from,reply);
#endif
    }
}
void release() {
    if(channel!=INVALID_SOCKET)closesocket(channel);
    channel=INVALID_SOCKET;
    subscribed.clear();
    retryMembership=false;
}
bool adapters(Links &result) {
    ULONG bytes=16*1024;
    std::vector<unsigned char> buf(bytes);
    for(int i=0;i<3 && bytes<=1024*1024;i++){
        buf.resize(bytes);
        auto *first=reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buf.data());
        auto rc=GetAdaptersAddresses(AF_INET,GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST |
            GAA_FLAG_SKIP_DNS_SERVER,nullptr,first,&bytes);
        if(rc==ERROR_BUFFER_OVERFLOW)continue;
        if(rc==ERROR_NO_DATA)return true;
        if(rc!=NO_ERROR)break;
        for(auto *a=first;a;a=a->Next) {
            if(a->OperStatus!=IfOperStatusUp ||
               (a->IfType!=IF_TYPE_ETHERNET_CSMACD && a->IfType!=IF_TYPE_IEEE80211))continue;
            for(auto *u=a->FirstUnicastAddress;u;u=u->Next){
                const auto bits=u->OnLinkPrefixLength;
                if(!bits || bits>32 || u->DadState!=IpDadStatePreferred || !u->Address.lpSockaddr ||
                    u->Address.lpSockaddr->sa_family!=AF_INET)continue;
                auto *addr=reinterpret_cast<sockaddr_in*>(u->Address.lpSockaddr);
                auto ip=ntohl(addr->sin_addr.s_addr);
                if(local(ip))result.push_back({ip,0xffffffffu<<(32-bits),a->IfIndex});
            }
        }
        return true;
    }
    return false;
}
void subscribe(){
    // One membership per interface, even if it owns multiple IPv4 aliases.
    // When Wi-Fi is still coming up, keep the Ethernet socket and its queue.
    for(const auto &net:links){
        if(std::find(subscribed.begin(),subscribed.end(),net.index)!=subscribed.end())continue;
        ip_mreq request{};
        request.imr_multiaddr.s_addr=htonl(group);
        request.imr_interface.s_addr=htonl(net.ip);
        if(!setsockopt(channel,IPPROTO_IP,IP_ADD_MEMBERSHIP,(char*)&request,sizeof request))
            subscribed.push_back(net.index);
    }
    retryMembership=false;
    for(const auto &net:links){
        if(std::find(subscribed.begin(),subscribed.end(),net.index)==subscribed.end()){
            retryMembership=true;
            break;
        }
    }
    if(subscribed.empty()){release();return;}
    notice="";
}
void openChannel() {
    release();
    notice="No active local IPv4 network.";
    if(links.empty())return;
    if(!listening && !listed){notice="";return;}
    notice="Discovery unavailable. Try Join by IP.";
    channel=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
    if(channel==INVALID_SOCKET)return;
    u_long nonblock=1;
    if(ioctlsocket(channel,FIONBIO,&nonblock)){release();return;}
    if(listening){
        BOOL reuse=TRUE;
        sockaddr_in bindAddr{};
        bindAddr.sin_family=AF_INET;
        bindAddr.sin_port=htons(browserPort());
        if(setsockopt(channel,SOL_SOCKET,SO_REUSEADDR,(char*)&reuse,sizeof reuse) ||
           bind(channel,(sockaddr*)&bindAddr,sizeof bindAddr)){release();return;}
        subscribe();
        return;
    }else{
        // QA still uses the group, but TTL zero confines its datagrams to this PC.
        DWORD ttl=(std::getenv("BO1_N4_QA") && std::getenv("NEXO_QA_LAN")) ? 0 : 1;
        if(setsockopt(channel,IPPROTO_IP,IP_MULTICAST_TTL,(char*)&ttl,sizeof ttl)){release();return;}
    }
    notice="";
}
bool retryTable=false;
uint32_t tableErrorSince=0;
void syncLinks(uint32_t now,bool force=false) {
#ifdef BO1_LOCAL_MODULES
    if(Ice::active()){release();notice="";return;}
#endif
    if(force && !notifications)
        NotifyUnicastIpAddressChange(AF_INET,changedAddress,nullptr,FALSE,&notifications);
    if(force && !interfaces)
        NotifyIpInterfaceChange(AF_INET,changedLink,nullptr,FALSE,&interfaces);
    if(!force && now-checked<500)return;
    // Avoid a synchronous interface-table walk on every interval in a match.
    const bool notified=dirty.exchange(false);
    const bool missing=(listening || listed) && channel==INVALID_SOCKET;
    if(!force && !notified){
        const bool retry=retryTable || missing || retryMembership || links.empty();
        if(interfaces && notifications && !retry)return;
        if(now-checked<(retry?2000u:8000u))return;
    }
    checked=now;
    Links fresh;
    const bool rebuilding=retryTable;
    if(!adapters(fresh)){
        // An API failure is different from a confirmed disconnect. Allow
        // short table rebuilds, but never resurrect a previous session.
        if(!retryTable)tableErrorSince=now;
        retryTable=true;
        if(!force && now-tableErrorSince<expireMs)return;
    }else retryTable=false;
    const bool changed=fresh!=links;
    if(changed){
        std::lock_guard<std::mutex> guard(linksLock);
        links.swap(fresh);
        list.keepReachable(links);
    }
    if(changed || force || notified || missing || (rebuilding && !retryTable))openChannel();
    else if(listening && retryMembership)subscribe();
}
}
bool secureLocalTarget(Endpoint to,Endpoint from){return localTarget(to,from);}
bool nearby(uint32_t ip) {
#ifdef BO1_LOCAL_MODULES
    if(virtualPeer(ip) || Ice::active())return Ice::live(ip);
#endif
    std::lock_guard<std::mutex> guard(linksLock);
    for(auto link:links)if(link.accepts(ip))return true;
    return false;
}
bool roomWorkPending(){return roomWork.load();}
bool roomPacket(const unsigned char *ip,unsigned port,const unsigned char *data,int size){
    if(!ip || !roomHeader(data,size,zombies))return false;
    Endpoint from{uint32_t(ip[0])<<24 | uint32_t(ip[1])<<16 | uint32_t(ip[2])<<8 | ip[3],port};
    if(!port || port>65535 || !nearby(from.ip))return true;
#ifdef BO1_LOCAL_MODULES
    if(!secureReady(from))return true;
#endif
    const uint32_t now=GetTickCount();
    if(hosting()){
        Endpoint to{};
        char alias[maxName+1]{};
        if(!readRoomRequest(data,size,zombies,to,virtualPeer(from.ip)?alias:nullptr) || !localTarget(to,from))return true;
        std::lock_guard<std::mutex> guard(roomLock);
        if(!hosting())return true;
        // At most one answer per endpoint per server poll, bounded even
        // when multiple controllers and clients share a single address.
        for(int i=0;i<inbox.count;++i)if(inbox.questions[i].from==from)return true;
        if(inbox.count<limit(false)){
            auto &question=inbox.questions[inbox.count++];
            question={from,to,getRoomInt(data+12),now};
            strcpy_s(question.alias,alias);
            roomWork.store(true);
        }
    }else{
        std::lock_guard<std::mutex> guard(roomLock);
        if(inbox.ticket && inbox.expected==from &&
           readRoomResponse(data,size,zombies,from,inbox.ticket,inbox.result,inbox.closed)){
            inbox.result.server.seen=now;
            inbox.ticket=0;
            inbox.ready=true;
            roomWork.store(true);
        }
    }
    return true;
}
void cancelRoom(){
    std::lock_guard<std::mutex> guard(roomLock);
    resetRoomLocked();
}
static bool probeRoom(Endpoint peer){
#ifdef BO1_LOCAL_MODULES
    if(!secureReady(peer))return false;
#endif
    if(!peer.port || peer.port>65535 || !nearby(peer.ip))return false;
    const uint32_t now=GetTickCount();
    if(probe.peer==peer && probe.active(now))return true;
    cancelRoom();
    probe.peer=peer;
    probe.since=now;
    probe.sent=now;
    pollRoom(now);
    return true;
}
bool requestRoom(Endpoint peer){
    return listening && probeRoom(peer);
}
// A lost final snapshot must not strand an active player. Poll only the
// authenticated game peer, without opening a discovery socket. join() clears
// the old browser ticket, so a late pre-game reply cannot end this match.
bool pollHostReturn(Endpoint peer){
    if(listening || hosting() || !probeRoom(peer))return false;
    pollRoom(GetTickCount());
    const auto *room=roomInfo(peer);
    return room && room->inLobby;
}
const RoomInfo *roomInfo(Endpoint peer){
    return peer==probe.peer && !probe.closed && probe.fresh(GetTickCount()) ? &probe.view : nullptr;
}
bool roomPending(Endpoint peer){
    return peer.port && peer==probe.peer && !probe.answered && probe.active(GetTickCount());
}
bool roomClosed(Endpoint peer){
    return peer==probe.peer && probe.closed && probe.fresh(GetTickCount());
}
bool hosting(){return host.load();}
void setJoinInProgress(bool enabled){lateJoin.store(enabled);}
void markInProgress(){if(hosting())runningMatch.store(true);}
bool inProgress(){return runningMatch.load();}
bool accepting(){return !hosting() || !inProgress() || lateJoin.load();}
bool acceptsPlayer(const unsigned char *ip){
    if(accepting())return true;
#ifdef BO1_LOCAL_MODULES
    return ip && Ice::inParty(uint32_t(ip[0])<<24 | uint32_t(ip[1])<<16 | uint32_t(ip[2])<<8 | ip[3]);
#else
    return false;
#endif
}
bool allow(const unsigned char *ip) {
    if(!hosting())return true;
    return nearby(uint32_t(ip[0])<<24 | uint32_t(ip[1])<<16 | uint32_t(ip[2])<<8 | ip[3]);
}
void address(char (&out)[32],unsigned port) {
    // Keep the pre-game address current after roaming / plugging a cable.
    const uint32_t now=GetTickCount();
    if(!listening && !hosting() && now-checked>=3000){
        checked=now;
        Links fresh;
        if(adapters(fresh)){
            std::lock_guard<std::mutex> guard(linksLock);
            links.swap(fresh);
        }
    }
    if(links.empty())out[0]=0;
    else Endpoint{links[(GetTickCount()/5000)%links.size()].ip,port}.format(out);
}
void stop(){
    host=false;
    cancelRoom();
    roomSession=0;
    runningMatch=false;
    lateJoin=true;
    if(notifications){CancelMibChangeNotify2(notifications);notifications=nullptr;}
    if(interfaces){CancelMibChangeNotify2(interfaces);interfaces=nullptr;}
    listening=false;
    listed=true;
    retryTable=false;
    release();
    list.count=0;
    notice="";
}
void refresh(){
    stop();
    listening=true;
    auto now=GetTickCount();
    discovery.start(now);
    syncLinks(now,true);
}
void closeList(){if(listening)stop();}
void setListed(bool enabled){
    if(listed==enabled)return;
    listed=enabled;
    if(!listening){
        if(!listed)release();
        checked=GetTickCount()-2000;
        lastSent=GetTickCount()-period;
    }
}
void activate(){
    runningMatch=false;
    roomSession=nextRoomId();
    lastSent=GetTickCount()-period;
    syncLinks(GetTickCount(),true);
    host=true;
}
bool prepare(){
    stop();
    const auto now=GetTickCount();
    checked=now;
    Links fresh;
    if(!adapters(fresh)){notice="Local network is changing. Try again.";return false;}
    {
        std::lock_guard<std::mutex> guard(linksLock);
        links.swap(fresh);
    }
    if(links.empty()
#ifdef BO1_LOCAL_MODULES
       && !Ice::active()
#endif
       ){stop();notice="No active local IPv4 network.";return false;}

    // No sockets or notifications until Start Match.
    return true;
}
const char *status(){return notice;}
const List &servers(){return list;}
void publish(const Server *s,const RoomInfo *room){
    if(!listening && !hosting())return;
    auto now=GetTickCount();
    if(listening){
        const int reads=discovery.budget(now,!list.count && channel!=INVALID_SOCKET && !probe.peer.port);
        if(!reads){
            if(roomWork.load())pollRoom(now);
            return;
        }
        list.prune(now);
        syncLinks(now);
        pollRoom(now); // Direct queries work even if multicast is unavailable.
        if(channel==INVALID_SOCKET)return;
        for(int i=0;i<reads;i++){
            unsigned char buf[128];
            sockaddr_in peer{};
            int len=sizeof peer;
            int n=recvfrom(channel,(char*)buf,sizeof buf,0,(sockaddr*)&peer,&len);
            if(n==SOCKET_ERROR){
                const int e=WSAGetLastError();
                if(e==WSAEMSGSIZE)continue;
                if(e==WSAENETDOWN || e==WSAENETRESET || e==WSAENOTSOCK){
                    release();notice="Reconnecting to local network...";
                }
                break;
            }
            Server row;
            uint32_t ip=ntohl(peer.sin_addr.s_addr);
            if(n!=int(Beacon{}.size()) || !local(ip) || !nearby(ip) || !decode(buf,n,ip,zombies,row))continue;
#ifdef BO1_LOCAL_MODULES
            if(!advertisedLabel(row.name))continue;
#endif
            list.update(row,now);
        }
    }else{
        const bool requested=roomWorkPending();
        if(!requested && now-lastSent<period)return;
#ifdef BO1_LOCAL_MODULES
        Server directoryRow{};
        if(s){
            directoryRow=*s;
            if(!secureLabel(directoryRow.name))return;
            s=&directoryRow;
        }
#endif
        if(s && requested)answerRooms(*s,room);
        if(now-lastSent<period)return;
        lastSent=now;
        syncLinks(now);
        if(!listed || !accepting() || channel==INVALID_SOCKET || !s || !valid(*s,zombies))return;
        sockaddr_in dest{};
        dest.sin_family=AF_INET;
        dest.sin_addr.s_addr=htonl(group);
        dest.sin_port=htons(browserPort());
        const auto packet=encode(*s,zombies);
        bool sent=false;
        retryMembership=false;
        for(auto link:links){
            in_addr addr{};
            addr.s_addr=htonl(link.ip);
            const bool ok=!setsockopt(channel,IPPROTO_IP,IP_MULTICAST_IF,(char*)&addr,sizeof addr) &&
                sendto(channel,(const char*)packet.data(),int(packet.size()),0,(sockaddr*)&dest,sizeof dest)==int(packet.size());
            sent|=ok;
            retryMembership|=!ok;
        }
        if(sent)notice="";
        else{notice="Discovery unavailable. Try Join by IP.";release();}
    }
}
}
