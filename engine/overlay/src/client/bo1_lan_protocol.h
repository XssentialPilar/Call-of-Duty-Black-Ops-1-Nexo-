#pragma once
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <array>
#include "bo1_network_version.h"

// Addresses are always in host byte order. The sender, never a field supplied
// in the advertisement, determines the IP used for the game's connect command.
namespace NexoLan {
constexpr unsigned discoveryPort=47741, group=0xefff2a33; // 239.255.42.51
constexpr int maxRows=32, period=500, pollMs=25, expireMs=5500;
constexpr int limit(bool zombies) { return zombies ? 4 : 18; }
constexpr int maxName=20;
struct LocalNames {char text[4][maxName+1]{};};
inline bool letterOrDigit(int c) {
    return (c>='A' && c<='Z') || (c>='a' && c<='z') || (c>='0' && c<='9');
}
inline bool nameChar(int c) {
    return letterOrDigit(c) || c==' ' || c=='-' || c=='_' || c=='.';
}
inline bool validName(const char *s) {
    if(!s || !*s || *s==' ')return false;
    bool word=false;
    int n=0;
    for(;s[n];++n){
        if(n>=maxName || !nameChar(s[n]) || (s[n]==' ' && s[n-1]==' '))return false;
        word|=letterOrDigit(s[n]);
    }
    return word && s[n-1]!=' ';
}
// Limit tiny datagrams on very fast displays. Use elapsed time, not an
// FPS divisor. Keep fractional credit, but never replay a stalled frame.
struct CommandClock {
    uint32_t last=0,credit=0;
    bool started=false;
    bool due(uint32_t now){
        const uint32_t elapsed=now-last;
        if(!started || elapsed>=8){started=true;last=now;credit=0;return true;}
        if(elapsed<2 || elapsed+credit<4)return false;
        credit=(elapsed+credit-4)%4;
        last=now;
        return true;
    }
};
struct Endpoint {
    uint32_t ip=0;
    unsigned port=0;
    bool operator==(const Endpoint &b) const {return ip==b.ip && port==b.port;}
    void format(char (&buf)[32]) const {
        std::snprintf(buf,sizeof buf,"%u.%u.%u.%u:%u",ip>>24,(ip>>16)&255,(ip>>8)&255,ip&255,port);
    }
};
constexpr bool virtualPeer(uint32_t ip) {
    return ip>=0xc0000201u && ip<=0xc0000212u;
}
constexpr bool local(uint32_t ip) {
    return (ip>>24)==10 || (ip>>20)==0xac1 || (ip>>16)==0xc0a8 || (ip>>16)==0xa9fe;
}
struct Link {
    uint32_t ip=0, mask=0, index=0;
    bool operator==(const Link &other)const {
        return ip==other.ip && mask==other.mask && index==other.index;
    }
    bool accepts(uint32_t peer) const {
        if(!mask || !local(peer) || !local(ip) || ((peer^ip)&mask))return false;
        return mask>=0xfffffffe || ((peer&~mask)!=0 && (peer|mask)!=0xffffffffu);
    }
};
inline bool parse(const char *s, Endpoint &result) {
    if(!s)return false;
    unsigned ip=0,port=3074;
    for(int i=0;i<=4;i++){
        unsigned n=0,digits=0;
        while(*s>='0' && *s<='9'){
            if(++digits>(i==4?5u:3u))return false;
            n=n*10+unsigned(*s++-'0');
        }
        if(!digits)return false;
        if(i==4){port=n;break;}
        if(n>255)return false;
        ip=ip*256+n;
        if(i==3 && !*s)break;
        if(*s++!=(i==3?':':'.'))return false;
    }
    if(*s || !local(ip) || !port || port>65535)return false;
    result={ip,port};
    return true;
}
struct Server {
    Endpoint address{};
    char name[25]{}, map[32]{}, mode[16]{};
    int players=0;
    uint32_t seen=0, generation=0; // Browser state only, never part of the beacon.
    bool sameMatch(const Server &other)const {
        return address==other.address && !std::strcmp(name,other.name) &&
            !std::strcmp(map,other.map) && !std::strcmp(mode,other.mode);
    }
};
// Fixed offsets, network byte order, zero padding. No struct casts or user
// strings passed through the command buffer. Only fully started hosts send.
// The game protocol (1044) is shared by multiple NEXO releases. Check the
// separate release field even on direct-IP joins that bypass discovery.
static_assert(NexoVersion::release!=0);
inline void putRoomInt(unsigned char *p,uint32_t n){
    for(int i=3;i>=0;--i){p[i]=static_cast<unsigned char>(n);n>>=8;}
}
inline uint32_t getRoomInt(const unsigned char *p){
    return uint32_t(p[0])<<24 | uint32_t(p[1])<<16 | uint32_t(p[2])<<8 | p[3];
}
constexpr size_t beaconReleaseOffset=85;
constexpr unsigned char beaconFormat=3;
using Beacon=std::array<unsigned char,beaconReleaseOffset+4>;
inline bool token(const char *str,bool display=false) {
    if(!*str)return false;
    for(;*str;++str){
        char c=*str;
        if((c>='a' && c<='z') || (c>='0' && c<='9') || c=='_')continue;
        if(!display || !((c>='A' && c<='Z') || c=='-' || c==' ' || c=='.'))return false;
    }
    return true;
}
template<size_t N> inline bool padded(const char (&field)[N]) {
    size_t n=0;
    while(n<N && field[n])++n;
    if(!n || n==N)return false;
    while(n<N)if(field[n++])return false;
    return true;
}
inline bool valid(const Server &s,bool zm) {
    return s.address.port && s.address.port<=65535 && s.players>=1 && s.players<=limit(zm)
        && padded(s.name) && padded(s.map) && padded(s.mode)
        && validName(s.name) && token(s.map) && token(s.mode)
        && (zm ? !std::strncmp(s.map,"zombie_",7) && s.map[7] && !std::strcmp(s.mode,"zom")
               : !std::strncmp(s.map,"mp_",3) && s.map[3] && std::strcmp(s.mode,"zom"));
}
inline Beacon encode(const Server &s,bool zm) {
    Beacon data={'N','X','L','1',beaconFormat,(unsigned char)limit(zm),(unsigned char)s.players,0,
        (unsigned char)(s.address.port>>8),(unsigned char)s.address.port,4,20}; // protocol 1044
    std::memcpy(data.data()+12,s.name,25);
    std::memcpy(data.data()+37,s.map,32);
    std::memcpy(data.data()+69,s.mode,16);
    putRoomInt(data.data()+beaconReleaseOffset,NexoVersion::release);
    return data;
}
inline bool decode(const unsigned char *p,size_t size,uint32_t source,bool zm,Server &s,bool viaIce=false) {
    if(!p || size!=Beacon{}.size() || !(viaIce?virtualPeer(source):local(source)) || std::memcmp(p,"NXL1",4) ||
       p[4]!=beaconFormat || p[5]!=limit(zm) || getRoomInt(p+beaconReleaseOffset)!=NexoVersion::release ||
       p[7] || p[10]!=4 || p[11]!=20 || p[36] || p[68] || p[84])return false;
    Server entry{};
    entry.address={source,unsigned(p[8])*256+p[9]};
    entry.players=p[6];
    std::memcpy(entry.name,p+12,25);
    std::memcpy(entry.map,p+37,32);
    std::memcpy(entry.mode,p+69,16);
    if(!valid(entry,zm))return false;
    s=entry;
    return true;
}
// Private, unicast room details on the game's existing UDP port. Older
// builds consume T5P1 control packets without dispatching them as gameplay.
// Queries, replies, shutdown notices and cards share the same release
// trailer. Even a control without an embedded beacon must match exactly.
struct RoomPlayer {
    char name[maxName+1]{};
    int rank=0; // Display level, zero when unavailable.
    bool loading=false; // High bit of the rank byte. Bit 6 remains reserved.
};
struct RoomInfo {
    Server server{};
    bool inProgress=false;
    bool inLobby=false; // The host is in the menus and no gameplay socket can accept a join.
    uint32_t session=0;
    RoomPlayer players[limit(false)]{};
};
constexpr uint32_t roomWaitMs=1600, roomRetryMs=400, roomRefreshMs=1000;
constexpr size_t roomBase=20, roomSlot=maxName+2;
constexpr size_t roomReleaseOffset=roomBase+Beacon{}.size()+limit(false)*roomSlot;
constexpr unsigned char roomFormat=2;
using RoomPacket=std::array<unsigned char,roomReleaseOffset+4>;
enum class RoomType:unsigned char { Query=1, Waiting, Playing, Closed, Lobby, Ended, Left };
inline bool roomHeader(const unsigned char *p,size_t size,bool zm){
    return p && size==RoomPacket{}.size() && !std::memcmp(p,"T5P1NXLR",8) &&
        p[8]==roomFormat && p[9]==limit(zm) && !p[11] && getRoomInt(p+12)!=0 &&
        getRoomInt(p+roomReleaseOffset)==NexoVersion::release;
}
inline RoomPacket roomMessage(RoomType kind,uint32_t ticket,bool zm){
    RoomPacket p={'T','5','P','1','N','X','L','R',roomFormat,static_cast<unsigned char>(limit(zm)),
        static_cast<unsigned char>(kind)};
    putRoomInt(p.data()+12,ticket);
    putRoomInt(p.data()+roomReleaseOffset,NexoVersion::release);
    return p;
}
inline RoomPacket roomRequest(Endpoint target,uint32_t ticket,bool zm){
    auto p=roomMessage(RoomType::Query,ticket,zm);
    putRoomInt(p.data()+16,target.ip);
    putRoomInt(p.data()+20,target.port);
    return p;
}
inline bool readRoomRequest(const unsigned char *p,size_t size,bool zm,Endpoint &target,char *alias=nullptr){
    if(!roomHeader(p,size,zm) || p[10]!=static_cast<unsigned char>(RoomType::Query))return false;
    const Endpoint dest{getRoomInt(p+16),getRoomInt(p+20)};
    if((!local(dest.ip) && !virtualPeer(dest.ip)) || !dest.port || dest.port>65535)return false;
    size_t end=24;
    if(alias && virtualPeer(dest.ip) && p[24]){
        char name[maxName+1]{};
        std::memcpy(name,p+24,sizeof name);
        if(!padded(name) || !validName(name))return false;
        std::memcpy(alias,name,sizeof name);
        end+=sizeof name;
    }
    for(size_t i=end;i<roomReleaseOffset;i++)if(p[i])return false;
    target=dest;
    return true;
}
inline bool roomMember(const RoomPlayer &entry,bool zm){
    return padded(entry.name) && validName(entry.name) && entry.rank>=0 && entry.rank<=(zm?0:50);
}
inline bool roomResponse(const RoomInfo &view,uint32_t ticket,bool zm,RoomPacket &packet){
    if(!ticket || !view.session || !valid(view.server,zm))return false;
    if(view.inLobby && view.inProgress)return false;
    auto p=roomMessage(view.inLobby?RoomType::Lobby:view.inProgress?RoomType::Playing:RoomType::Waiting,ticket,zm);
    putRoomInt(p.data()+16,view.session);
    const auto beacon=encode(view.server,zm);
    std::memcpy(p.data()+roomBase,beacon.data(),beacon.size());
    auto *slot=p.data()+roomBase+beacon.size();
    for(int i=0;i<view.server.players;++i,slot+=roomSlot){
        const auto &player=view.players[i];
        if(!roomMember(player,zm))return false;
        std::memcpy(slot,player.name,sizeof player.name);
        slot[maxName+1]=static_cast<unsigned char>(player.rank|(player.loading?0x80:0));
    }
    packet=p;
    return true;
}
inline bool readRoomResponse(const unsigned char *p,size_t size,bool zm,Endpoint source,
                             uint32_t ticket,RoomInfo &view,bool &closed){
    if(!roomHeader(p,size,zm) || getRoomInt(p+12)!=ticket ||
       (!local(source.ip) && !virtualPeer(source.ip)) || !source.port || source.port>65535)return false;
    const auto kind=static_cast<RoomType>(p[10]);
    if(kind==RoomType::Closed){
        for(size_t i=16;i<roomReleaseOffset;++i)if(p[i])return false;
        view={};closed=true;return true;
    }
    if(kind!=RoomType::Waiting && kind!=RoomType::Playing && kind!=RoomType::Lobby)return false;
    RoomInfo entry{};
    entry.session=getRoomInt(p+16);
    entry.inProgress=kind==RoomType::Playing;
    entry.inLobby=kind==RoomType::Lobby;
    if(!entry.session || !decode(p+roomBase,Beacon{}.size(),source.ip,zm,entry.server,virtualPeer(source.ip)) ||
       !(source==entry.server.address))return false;
    const auto *slot=p+roomBase+Beacon{}.size();
    for(int i=0;i<entry.server.players;++i,slot+=roomSlot){
        auto &player=entry.players[i];
        std::memcpy(player.name,slot,sizeof player.name);
        player.loading=(slot[maxName+1]&0x80)!=0;
        player.rank=slot[maxName+1]&0x7f;
        if(!roomMember(player,zm))return false;
    }
    for(;slot<p+roomReleaseOffset;++slot)if(*slot)return false;
    view=entry;closed=false;return true;
}
struct List {
    Server rows[maxRows]{};
    int count=0;
    uint32_t serial=0;
    int find(Endpoint a)const {
        for(int i=0;i<count;i++)if(rows[i].address==a)return i;
        return -1;
    }
    // Keep the selected endpoint pinned while the player types. A different
    // match at the same IP and port must be explicitly selected again.
    const Server *current(const Server &chosen,uint32_t now) const {
        int i=find(chosen.address);
        if(i<0)return nullptr;
        const auto &live=rows[i];
        return now-live.seen<expireMs && live.generation==chosen.generation &&
            live.sameMatch(chosen)?&live:nullptr;
    }
    template<class Predicate> void retain(Predicate keep){
        int dst=0;
        for(int i=0;i<count;i++){
            if(!keep(rows[i]))continue;
            if(i!=dst)rows[dst]=rows[i];
            ++dst;
        }
        count=dst;
    }
    void prune(uint32_t now) {
        retain([now](const Server &s){return now-s.seen<expireMs;});
    }
    template<class Links> void keepReachable(const Links &links){
        retain([&links](const Server &s){
            for(const Link &link:links)if(link.accepts(s.address.ip))return true;
            return false;
        });
    }
    void update(Server row,uint32_t now) {
        int i=find(row.address);
        if(i<0 && count==maxRows)return;
        // A disappearance, changed map or new host invalidates a pending
        // selection even if the old name and map return before confirmation.
        row.generation=i>=0 && now-rows[i].seen<expireMs && rows[i].sameMatch(row)
            ? rows[i].generation : ++serial;
        row.seen=now;
        rows[i<0?count++:i]=row;
    }
};
}
