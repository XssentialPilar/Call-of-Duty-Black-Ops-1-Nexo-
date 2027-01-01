#pragma once
#include "bo1_lan_protocol.h"
#include <string_view>

// The application protocol accepted by the PC builds after DTLS. Control
// packets (ICE, cards, lobby) have their own parsers before this boundary.
// Never tokenize a remote command to decide whether to accept it.
namespace NexoLan::GameWire {
using View=std::string_view;
using Byte=unsigned char;
constexpr int fragmentBytes=1088;
constexpr unsigned clientBuffer=2048, serverBuffer=65536;
constexpr unsigned maxInfo=1023; // excluding the NUL in the native array
static_assert(fragmentBytes+12+53+10<=1180);
static_assert(serverBuffer<=128u*fragmentBytes); // four acknowledgement words

inline bool starts(View s,View prefix){
    return s.size()>=prefix.size() && s.substr(0,prefix.size())==prefix;
}
inline bool keyIs(View text,View key){
    if(text.size()!=key.size())return false;
    for(size_t i=0;i<key.size();++i){
        char c=text[i];
        if(c>='A' && c<='Z')c=char(c+'a'-'A');
        if(c!=key[i])return false;
    }
    return true;
}
inline bool privateField(View key){
    return keyIs(key,"ip") || keyIs(key,"net_ip") || keyIs(key,"net_port") ||
           keyIs(key,"port") || keyIs(key,"address") || keyIs(key,"hostname") ||
           keyIs(key,"computername") || keyIs(key,"sv_hostname");
}
// In Online the socket layer only sees synthetic slots. A guest can
// address slot zero and the server can address the occupied guest slots.
inline bool peerSlot(Endpoint remote,Endpoint host,bool localHost,bool zm){
    if(remote.port!=host.port || !virtualPeer(remote.ip))return false;
    return localHost?(remote.ip>host.ip && remote.ip-host.ip<unsigned(limit(zm))):remote==host;
}
inline bool decimal(View s,uint32_t positive=2147483647u,uint32_t negative=2147483648u){
    const bool minus=!s.empty() && s[0]=='-';
    if(minus)s.remove_prefix(1);
    const auto limit=minus?negative:positive;
    if(s.empty() || s.size()>10 || !limit)return false;
    uint32_t value=0;
    for(char c:s){
        if(c<'0' || c>'9')return false;
        const auto digit=uint32_t(c-'0');
        if(value>limit/10 || (value==limit/10 && digit>limit%10))return false;
        value=value*10+digit;
    }
    return true;
}
inline bool text(View s){
    for(unsigned char c:s)
        if(c<32 || c==127 || c=='"' || c==';')return false;
    return true;
}
inline bool info(View s,bool joining,bool zm){
    if(s.empty() || s.size()>maxInfo || !text(s))return false;
    bool name=false,protocol=false,qport=false,challenge=false,mode=false,direct=false;
    unsigned fields=0;
    while(!s.empty()){
        if(s.front()!='\\' || ++fields>64)return false;
        s.remove_prefix(1);
        const auto split=s.find('\\');
        if(!split || split>63)return false;
        const View key=s.substr(0,split);
        for(char c:key)if(!letterOrDigit(c) && c!='_' && c!='-')return false;
        if(privateField(key))return false;
        s.remove_prefix(split+1);
        const View value=s.substr(0,s.find('\\'));
        if(value.size()>511)return false;
        s.remove_prefix(value.size());
        if(keyIs(key,"name")){
            if(name || value.empty() || value.size()>maxName)return false;
            char tmp[maxName+1]{};
            std::memcpy(tmp,value.data(),value.size());
            if(!validName(tmp))return false;
            name=true;
        }else if(keyIs(key,"clanabbrev") && value.size()>4)return false;
        else if(keyIs(key,"protocol")){
            if(protocol || value!="1044")return false;
            protocol=true;
        }else if(keyIs(key,"qport")){
            // qport is a signed game channel identifier, not the UDP port.
            if(qport || !decimal(value,65535,32768) || value=="0")return false;
            qport=true;
        }else if(keyIs(key,"challenge")){
            if(challenge || !decimal(value))return false;
            challenge=true;
        }else if(keyIs(key,"openblops_mode")){
            if(mode || value!=(zm?"sp":"mp"))return false;
            mode=true;
        }else if(keyIs(key,"openblops_direct")){
            if(direct || value!="1")return false;
            direct=true;
        }
    }
    return name && (!joining || (protocol && qport && challenge && mode && direct));
}
inline bool update(const char *s,bool zm){
    if(!s)return false;
    size_t n=0;
    while(n<=maxInfo && s[n])++n;
    return n<=maxInfo && info({s,n},false,zm);
}
inline bool assetName(View s){
    if(s.empty() || s.size()>63)return false;
    for(char c:s)if(!letterOrDigit(c) && c!='_' && c!='-')return false;
    return true;
}
inline bool voice(View s,bool toHost,bool zm){
    // "v\0" is followed by qport on client messages only.
    size_t pos=toHost?4:2;
    if(pos>=s.size())return false;
    const auto count=Byte(s[pos++]);
    if(!count || count>40)return false;
    for(unsigned i=0;i<count;++i){
        if(!toHost && (pos>=s.size() || Byte(s[pos++])>=limit(zm)))return false;
        if(pos>=s.size())return false;
        const auto bytes=Byte(s[pos++]);
        if(!bytes || bytes>s.size()-pos)return false;
        pos+=bytes;
    }
    return pos==s.size();
}
inline bool connectionless(View s,bool toHost,bool zm){
    if(starts(s,View("v\0",2)))return voice(s,toHost,zm);
    if(toHost){
        if(s=="getchallenge 0")return true;
        // The class transport additionally verifies the schema, owner,
        // chunk index and checksum before accepting any class data.
        if(!zm && starts(s,"obclasses\n"))return s.size()>34 && s.size()<=34+960;
        if(s.size()<=10 || s.size()>=1024 || !starts(s,"connect \"") || s.back()!='"')return false;
        return info(s.substr(9,s.size()-10),true,zm);
    }
    if(!zm && starts(s,"obclassAck\n"))return s.size()==35;
    if(s=="fastrestart" || s=="disconnect")return true;
    if(starts(s,"challengeResponse "))return decimal(s.substr(18));
    if(starts(s,"error\n") || starts(s,"disconnect ")){
        s.remove_prefix(s[0]=='e'?6:11);
        return !s.empty() && s.size()<=255 && text(s);
    }
    if(starts(s,"connectResponse ")){
        s.remove_prefix(16);
        if(s.empty())return true;
        if(s.front()!='"')return assetName(s);
        s.remove_prefix(1);
        const auto end=s.find('"');
        if(zm || end==View::npos || (end && !assetName(s.substr(0,end))))return false;
        s.remove_prefix(end+1);
        return s==" obclasses1" || s==" obclasses1 nxp1";
    }
    if(starts(s,"loadingnewmap\n")){
        s.remove_prefix(14);
        const auto sep=s.find('\n');
        return sep!=View::npos && assetName(s.substr(0,sep)) && assetName(s.substr(sep+1));
    }
    if(zm && starts(s,"newClientState ")){
        s.remove_prefix(15);
        const auto sep=s.find(' ');
        return sep!=View::npos && decimal(s.substr(0,sep),3,0) && decimal(s.substr(sep+1),255,0);
    }
    return false;
}

inline unsigned little16(const Byte *p){return unsigned(p[0]) | (unsigned(p[1])<<8);}
inline bool fragment(unsigned index,unsigned last,unsigned stride,unsigned count,unsigned capacity){
    return stride==fragmentBytes && index<=last && last<128 && count && count<=stride &&
           (index==last || count==stride) && last*stride<capacity && index*stride+count<=capacity;
}
inline bool allow(const Byte *p,unsigned n,bool toHost,bool zm){
    if(!p || n<4)return false;
    if(p[0]==255 && p[1]==255 && p[2]==255 && p[3]==255)
        return connectionless({reinterpret_cast<const char *>(p+4),n-4},toHost,zm);
    const unsigned header=toHost?6:4;
    if(!(p[3]&0x80))return n>=header+(toHost?9:4) && n<header+fragmentBytes;
    if(n<header+6)return false;
    const auto *f=p+header;
    const unsigned count=little16(f+4);
    const bool ack=(p[3]&0x20)!=0;
    // ACKs describe the opposite direction's transfer.
    const auto capacity=(toHost!=ack)?clientBuffer:serverBuffer;
    return fragment(f[0],f[1],little16(f+2),count,capacity) &&
           n==header+6+(ack?16:count);
}
}
