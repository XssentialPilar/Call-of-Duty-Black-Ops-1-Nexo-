#pragma once
#include "bo1_lan_cards.h"

// Optional MP controls inside established DTLS sessions. The shared room
// envelope checks the NEXO release before any card payload is dispatched.
// No profile keys, file paths, native structs or texture bytes are exchanged.
namespace NexoLan::Cards::Protocol {
using Byte=unsigned char;
constexpr auto directory=RoomType(8),request=RoomType(9),image=RoomType(10);
constexpr int capacity=limit(false),stride=maxName+1+1+4;
constexpr Byte absent=255;
static_assert(24+stride*capacity<=roomReleaseOffset && 26+Wire{}.size()<=roomReleaseOffset);
inline bool control(const Byte *p,int n){
    return roomHeader(p,n,false) && p[10]>=Byte(directory) && p[10]<=Byte(image);
}
inline bool zeros(const Byte *p,size_t offset){
    for(;offset<roomReleaseOffset;++offset)if(p[offset])return false;
    return true;
}
inline bool newer(uint32_t next,uint32_t last){
    return next && (!last || (next!=last && next-last<0x80000000u));
}
inline uint32_t advance(uint32_t &counter){
    if(!++counter)++counter;
    return counter;
}
struct Picture {
    uint32_t id=0;
    Wire data{};
    // A presentation hint, never a source of permissions, XP or unlocks.
    Byte level=0,prestige=0;
    void encode(Byte *out)const{
        std::memcpy(out,data.data(),data.size());
        out[data.size()]=level;
        out[data.size()+1]=prestige;
    }
    bool decode(const Byte *in){
        std::memcpy(data.data(),in,data.size());
        level=in[data.size()];
        prestige=in[data.size()+1];
        return level<=50 && prestige<=15 && (level || !prestige) &&
               (data==Wire{} ? level==0 : valid(data));
    }
};
struct Row {
    char name[maxName+1]{};
    Byte slot=absent;
    Picture picture{};
};
struct Catalog {
    uint32_t version=0;
    int count=0;
    bool game=false;
    Row rows[capacity]{};

    bool matches(const RoomInfo *room)const{
        if(!room || !version || count!=room->server.players || game==room->inLobby)return false;
        for(int i=0;i<count;++i)if(std::strcmp(rows[i].name,room->players[i].name))return false;
        return true;
    }
    bool get(int row,Wire &out)const{
        if(row<0 || row>=count || !rows[row].picture.data[0])return false;
        out=rows[row].picture.data;
        return true;
    }
    void encode(RoomPacket &packet,int own,uint32_t upload)const{
        packet=roomMessage(directory,version,false);
        packet[16]=Byte(count);packet[17]=own<0?absent:Byte(own);
        packet[18]=Byte(game);packet[19]=1;
        putRoomInt(packet.data()+20,upload);
        auto *p=packet.data()+24;
        for(int i=0;i<count;++i,p+=stride){
            std::memcpy(p,rows[i].name,sizeof rows[i].name);
            p[maxName+1]=rows[i].slot;
            putRoomInt(p+maxName+2,rows[i].picture.id);
        }
    }
};

// Lives in the authenticated host-side Peer. A browser may see a catalog
// after a verified room response, but only an assigned player may publish.
struct Channel {
    int own=-1;
    Picture uploaded{};
    uint32_t acknowledged=0,upload=0,wants=0,lastEdit=0,lastSend=0,inspected=0;
    unsigned attempts=0;
    bool viewing=false,supported=false;

    bool eligible(uint32_t now)const{return own>=0 || (viewing && now-inspected<expireMs);}
    void receive(const Byte *p,const Catalog &list,uint32_t now,uint32_t &ids){
        if(!eligible(now) || p[10]!=Byte(request) || getRoomInt(p+12)!=list.version)return;
        const uint32_t update=getRoomInt(p+16),mask=getRoomInt(p+20);
        if((mask>>list.count) || !zeros(p,update?26+Wire{}.size():24))return;
        if(update && own<0)return;
        if(newer(update,upload) && (!upload || now-lastEdit>=1000)){
            Picture next{};
            if(!next.decode(p+24))return;
            if(next.data!=uploaded.data || next.level!=uploaded.level || next.prestige!=uploaded.prestige){
                if(next.data[0])next.id=advance(ids);
                uploaded=next;
            }
            upload=update;
            lastEdit=now;
            // Echo the accepted revision, even if only the local profile
            // changed and its public bytes happen to match the old ones.
            acknowledged=0;
        }else acknowledged=list.version;
        supported=true;
        attempts=0;
        wants=mask;
    }
    bool next(const Catalog &list,uint32_t now,RoomPacket &packet){
        if(!list.version || !eligible(now) || now-lastSend<80)return false;
        if(acknowledged!=list.version){
            // Older builds never acknowledge the optional extension.
            if(!supported && attempts>=7)return false;
            const unsigned delay=attempts==0?0:attempts<4?480:attempts<7?2400:30000;
            if(now-lastSend<delay)return false;
            list.encode(packet,own,upload);
            ++attempts;
            lastSend=now;
            return true;
        }
        for(int i=0;i<list.count;++i)if(wants&(1u<<i)){
            wants&=~(1u<<i);
            const auto &pic=list.rows[i].picture;
            if(!pic.id)continue;
            packet=roomMessage(image,pic.id,false);
            pic.encode(packet.data()+16);
            lastSend=now;
            return true;
        }
        return false;
    }
};

// A single guest has exactly one authenticated host. Every card ID belongs
// to this session alone and changes when its owner edits or changes profile.
struct Receiver {
    int own=-1;
    uint32_t confirmed=0,missing=0,sent=0,lastSend=0,lastProgress=0;
    bool dirty=false;
    void receive(const Byte *p,Catalog &list,uint32_t now){
        const uint32_t id=getRoomInt(p+12);
        if(p[10]==Byte(image)){
            if(!missing || !zeros(p,18+Wire{}.size()))return;
            for(int i=0;i<list.count;++i)if((missing&(1u<<i)) && list.rows[i].picture.id==id){
                Picture next{id};
                if(!next.decode(p+16) || !next.data[0])return;
                list.rows[i].picture=next;
                missing&=~(1u<<i);
                lastProgress=now;
                return;
            }
            return;
        }
        if(p[10]!=Byte(directory) || (id!=list.version && !newer(id,list.version)))return;
        const int count=p[16],owner=p[17]==absent?-1:p[17];
        if(!count || count>capacity || owner>=count || owner==0 || p[18]>1 ||
           p[19]!=1 || !zeros(p,24+stride*count))return;
        Catalog next{};
        next.count=count;next.version=id;next.game=p[18]!=0;
        uint32_t needed=0,slots=0;
        const Byte *entry=p+24;
        for(int i=0;i<count;++i,entry+=stride){
            auto &r=next.rows[i];
            std::memcpy(r.name,entry,sizeof r.name);
            if(!padded(r.name) || !validName(r.name))return;
            r.slot=entry[maxName+1];
            if(next.game){
                if(r.slot>=capacity || (slots&(1u<<r.slot)))return;
                slots|=1u<<r.slot;
            }else if(r.slot!=absent)return;
            r.picture.id=getRoomInt(entry+maxName+2);
            if(!r.picture.id)continue;
            for(int j=0;j<i;++j)if(next.rows[j].picture.id==r.picture.id)return;
            for(int j=0;j<list.count;++j)if(list.rows[j].picture.id==r.picture.id){
                r.picture=list.rows[j].picture;
                break;
            }
            if(!r.picture.data[0])needed|=1u<<i;
        }
        list=next;
        own=owner;
        confirmed=getRoomInt(p+20);
        missing=needed;
        dirty=true;
    }
    bool next(const Catalog &list,const Picture &local,uint32_t now,RoomPacket &packet){
        if(!list.version || now-lastSend<100)return false;
        const auto upload=own>=0?local.id:0u;
        if(!dirty && sent==upload && ((!missing && (!upload || confirmed==upload)) ||
           now-lastSend<600 || now-lastProgress<600))return false;
        packet=roomMessage(request,list.version,false);
        putRoomInt(packet.data()+20,missing);
        if(upload && upload!=confirmed){
            putRoomInt(packet.data()+16,upload);
            local.encode(packet.data()+24);
        }
        dirty=false;
        sent=upload;
        lastSend=now;
        return true;
    }
};
}
