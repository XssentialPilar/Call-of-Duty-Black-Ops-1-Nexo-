#pragma once
#include <algorithm>
#include <array>
#include <vector>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>

// Both peers derive the same ordered list from their local stats.ddl.
// The wire format has no addresses, field widths, arbitrary commands or strings.
// Routing and peer identity come from the already established game transport.
namespace GuestStats {
using Byte=unsigned char;
enum class Kind:Byte { Counter, Tier, Pro, XP, CP, Prestige, Rank, Lifetime };
// The shared T5 enum contains administrative/account fields as well as
// rewards. PLEVEL is the actual name used by LiveStats_GetPrestige.
inline bool classifyPlayerStat(const char *name,Kind &kind){
    if(!name || !*name)return false;
    char key[128]{};
    for(unsigned i=0;name[i];++i){
        if(i>=sizeof key-1)return false;
        char c=name[i];key[i]=c>='a' && c<='z'?char(c-32):c;
    }
    auto is=[&](const char *s){return !std::strcmp(key,s);};
    for(auto reserved:{"RESET","TOKEN","BANNED","GAMETYPEBAN","TIMESTAMP","TIME_STAMP",
                       "PURCHASE","BACKUP","STATS_VERSION","MAPPACKMASK","LAST_ESCROW",
                       "TIMEWHENNEXTHOST","BADHOSTCOUNT","LEADERBOARDFAILURES","CURRENCYSPENT"})
        if(std::strstr(key,reserved))return false;
    if(is("RANKXP"))kind=Kind::XP;
    else if(is("CODPOINTS"))kind=Kind::CP;
    else if(is("PLEVEL") || is("PRESTIGE"))kind=Kind::Prestige;
    else if(is("RANK"))kind=Kind::Rank;
    else if(is("KILLS") || is("DEATHS") || is("HEADSHOTS") || is("ASSISTS") ||
            is("TIME_PLAYED_TOTAL") || is("WINS") || is("LOSSES") || is("TIES") ||
            is("LIFETIME_EARNINGS"))kind=Kind::Lifetime;
    else kind=Kind::Counter;
    return true;
}
inline bool mutableReward(Kind kind){
    // Rank is derived locally from XP. Prestige requires a local action.
    return kind!=Kind::Prestige && kind!=Kind::Rank;
}
inline bool useNormal(Kind kind){return kind==Kind::CP || kind==Kind::Prestige;}
struct Field {unsigned offset,bits;Kind kind;};
constexpr unsigned maxFields=24000, maxSeed=48000, maxBatch=32;
struct Catalog {
    std::vector<Field> fields;
    uint32_t key=2166136261u;
    void mix(uint32_t word){ key=(key^word)*16777619u; }
    bool finish(unsigned bytes){
        if(fields.empty() || fields.size()>maxFields)return false;
        std::sort(fields.begin(),fields.end(),[](Field a,Field b){return a.offset<b.offset;});
        unsigned end=320;
        for(auto f:fields){
            if(!f.bits || f.bits>32 || f.offset<end || f.offset>=bytes*8 || f.bits>bytes*8-f.offset)return false;
            end=f.offset+f.bits;
            mix(f.offset);mix(f.bits);mix(unsigned(f.kind));
        }
        return true;
    }
    unsigned find(unsigned offset) const{
        auto pos=std::lower_bound(fields.begin(),fields.end(),offset,[](Field f,unsigned v){return f.offset<v;});
        return pos==fields.end() || pos->offset!=offset?maxFields:unsigned(pos-fields.begin());
    }
};
inline unsigned read(const Byte *data,Field f){
    unsigned v=0;
    for(unsigned i=0;i<f.bits;++i)v|=unsigned((data[(f.offset+i)/8]>>((f.offset+i)%8))&1)<<i;
    return v;
}
inline void write(Byte *data,Field f,unsigned value){
    for(unsigned i=0;i<f.bits;++i){
        auto &b=data[(f.offset+i)/8];
        auto mask=1u<<((f.offset+i)%8);
        b=Byte((b&~mask)|((value>>i&1)?mask:0));
    }
}
inline bool valid(Field f,unsigned v,unsigned xpCap,unsigned cpCap){
    if(f.bits<32 && v>=(1u<<f.bits))return false;
    switch(f.kind){
        case Kind::XP:return v<=xpCap;
        case Kind::CP:return v<=cpCap;
        case Kind::Rank:return v<50;
        case Kind::Prestige:return v<=15;
        case Kind::Tier:return v<=31;
        case Kind::Pro:return v<=1;
        default:return v<=0x7fffffffu;
    }
}
inline void put(std::vector<Byte> &v,unsigned x,int bytes){
    while(bytes--){v.push_back(Byte(x));x>>=8;}
}
inline unsigned get(const Byte *p,unsigned n){
    unsigned v=0;
    while(n)v=(v<<8)|p[--n];
    return v;
}
// Dense bit packing has a fixed size for this version of the schema, including
// zero progress. Only the allowlisted integers are serialized.
inline unsigned payload(const Catalog &c){
    unsigned bits=0;
    for(auto f:c.fields)bits+=f.bits;
    return (bits+7)/8;
}
inline bool pack(const Catalog &c,const Byte *normal,const Byte *account,std::vector<Byte> &out){
    unsigned n=payload(c);
    if(!normal || !account || !n || n>maxSeed)return false;
    put(out,c.key,4);
    auto start=out.size();
    out.resize(start+n,0);
    unsigned bit=0;
    for(auto f:c.fields){
        const unsigned value=read(useNormal(f.kind)?normal:account,f);
        write(out.data()+start,{bit,f.bits,f.kind},value);
        bit+=f.bits;
    }
    return true;
}
inline bool unpack(const Catalog &c,const Byte *src,size_t n,Byte *normal,Byte *account,unsigned xpCap,unsigned cpCap){
    if(!src || !normal || !account || n<5 || n>maxSeed+4 || get(src,4)!=c.key || n!=payload(c)+4)return false;
    unsigned bit=0;
    for(auto f:c.fields){
        if(!valid(f,read(src+4,{bit,f.bits,f.kind}),xpCap,cpCap))return false;
        bit+=f.bits;
    }
    // Reject data hidden in unused high bits of the final byte.
    if((bit&7u) && (src[n-1]>>(bit&7u)))return false;
    bit=0;
    for(auto f:c.fields){
        auto value=read(src+4,{bit,f.bits,f.kind});
        write(normal,f,value);write(account,f,value);bit+=f.bits;
    }
    return true;
}
// A reusable slot is not a player identity. Check both the server-assigned
// challenge and negotiated qport on enqueue and again before transmission.
// These fields bind the queue to the connection, not a substitute for DTLS.
struct Recipient {
    unsigned slot=32,qport=0,challenge=0;
    bool matches(unsigned index,unsigned port,unsigned nonce) const{
        return slot<32 && slot==index && qport==port && challenge==nonce;
    }
};
struct Change { unsigned id,from,to; };
inline void hex(std::string &s,unsigned v,unsigned digits){
    while(digits)s.push_back("0123456789abcdef"[(v>>(4*--digits))&15]);
}
inline std::string encode(unsigned session,unsigned seq,const Change *items,unsigned n){
    std::string out;out.reserve(16+20*n);
    hex(out,session,8);hex(out,seq,8);
    for(unsigned i=0;i<n;++i){hex(out,items[i].id,4);hex(out,items[i].from,8);hex(out,items[i].to,8);}
    return out;
}
struct Receiver {
    unsigned session{},seq{},xpCap{},cpCap{};
    std::vector<unsigned> values;
    bool accept(const Catalog &c,const char *p,Byte *data,Change *changes,unsigned &count){
        count=0;
        if(!p || !data || !changes || values.size()!=c.fields.size() || !session)return false;
        size_t n=0;
        while(n<=16+maxBatch*20 && p[n])++n;
        if(n<36 || n>16+maxBatch*20 || (n-16)%20)return false;
        for(size_t i=0;i<n;++i)if(!(p[i]>='0'&&p[i]<='9') && !(p[i]>='a'&&p[i]<='f'))return false;
        auto take=[&](int digits){
            unsigned x=0;
            while(digits--){const char ch=*p++;x=x*16u+unsigned(ch<='9'?ch-'0':ch-'a'+10);}
            return x;
        };
        if(seq==0xffffffffu || take(8)!=session || take(8)!=seq+1u)return false;
        const unsigned total=unsigned((n-16)/20);
        for(unsigned i=0;i<total;++i){
            auto &d=changes[i];
            d={take(4),take(8),take(8)};
            if(d.id>=values.size() || d.from!=values[d.id])return false;
            auto f=c.fields[d.id];
            if(!valid(f,d.to,xpCap,cpCap) || !mutableReward(f.kind))return false;
            if(f.kind!=Kind::Counter && d.to<d.from)return false;
            for(unsigned j=0;j<i;++j)if(changes[j].id==d.id)return false;
        }
        for(unsigned i=0;i<total;++i){
            auto d=changes[i];values[d.id]=d.to;
            write(data,c.fields[d.id],d.to);
        }
        count=total;++seq;
        return true;
    }
};
}
