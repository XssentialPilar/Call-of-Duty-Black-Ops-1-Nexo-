// RFC 6887 MAP and RFC 6886 UDP. This file is also used by the offline tests.
// All IPv4 values are in network byte order. Port numbers are in host order.
constexpr unsigned leaseSeconds=120;
struct Endpoint4 {
    uint32_t ip=0;
    unsigned port=0;
    bool operator==(const Endpoint4 &other)const{return ip==other.ip && port==other.port;}
};
bool lanAddress(uint32_t ip){
    const auto n=ntohl(ip);
    return (n>>24)==10 || (n>>20)==0xac1 || (n>>16)==0xc0a8;
}
bool internetAddress(uint32_t ip){
    const auto n=ntohl(ip);
    return !lanAddress(ip) && (n>>24)!=0 && (n>>24)!=127 && (n>>24)<224 &&
        (n>>22)!=0x191 && (n>>16)!=0xa9fe && (n>>17)!=0x6309 &&
        (n>>8)!=0xc00000 && (n>>8)!=0xc00002 && (n>>8)!=0xc63364 &&
        (n>>8)!=0xcb0071 && (n&255)!=255;
}
bool durationOK(unsigned seconds){return seconds>=30 && seconds<=300;}
struct Request {
    Endpoint4 local,external;
    Byte nonce[12]{};
    unsigned duration=0;
    static unsigned read16(const Byte *p){return (unsigned(p[0])<<8)|p[1];}
    static unsigned read32(const Byte *p){return (read16(p)<<16)|read16(p+2);}
    static void put16(Byte *p,unsigned n){p[0]=Byte(n>>8);p[1]=Byte(n);}
    static void put32(Byte *p,unsigned n){put16(p,n>>16);put16(p+2,n);}
    static void mapped(Byte *p,uint32_t ip){
        p[10]=p[11]=255;std::memcpy(p+12,&ip,4);
    }
    void pcp(Byte (&out)[60],bool release)const{
        std::memset(out,0,sizeof out);
        out[0]=2;out[1]=1;put32(out+4,release?0:leaseSeconds);
        mapped(out+8,local.ip);
        std::memcpy(out+24,nonce,12);out[36]=IPPROTO_UDP;
        put16(out+40,local.port);
        put16(out+42,external.port?external.port:local.port);
        // RFC 6887 sections 5 and 11.1. A first NAT44 MAP must suggest
        // ::ffff:0.0.0.0. Leaving these 16 bytes zero asks for IPv6.
        mapped(out+44,external.ip);
    }
    bool pcpResult(const Byte *p,int n){
        const Byte prefix[12]={0,0,0,0,0,0,0,0,0,0,255,255};
        if(n<60 || n%4 || p[0]!=2 || p[1]!=129 || p[3] ||
           std::memcmp(p+24,nonce,12) || p[36]!=IPPROTO_UDP || read16(p+40)!=local.port ||
           std::memcmp(p+44,prefix,12) || !read16(p+42) || !read32(p+4))return false;
        std::memcpy(&external.ip,p+56,4);
        external.port=read16(p+42);duration=read32(p+4);return true;
    }
    bool pmpAddress(const Byte *p,int n){
        if(n!=12 || p[0] || p[1]!=128 || read16(p+2))return false;
        std::memcpy(&external.ip,p+8,4);return internetAddress(external.ip);
    }
    void pmp(Byte (&out)[12],bool release)const{
        std::memset(out,0,sizeof out);
        out[1]=1;put16(out+4,local.port);
        if(!release){
            put16(out+6,external.port?external.port:local.port);
            put32(out+8,leaseSeconds);
        }
    }
    bool pmpResult(const Byte *p,int n){
        if(n!=16 || p[0] || p[1]!=129 || read16(p+2) || read16(p+8)!=local.port ||
           !read16(p+10) || !read32(p+12))return false;
        external.port=read16(p+10);duration=read32(p+12);return true;
    }
    bool usable(uint32_t observed)const{
        return internetAddress(external.ip) && (!observed || observed==external.ip) &&
               external.port>=1024 && external.port<=65535 && durationOK(duration);
    }
};
struct Candidates {
    Endpoint4 local{};
    uint32_t observed=0;
    bool global=false,publicV4=false,duplicate=false;
    Endpoint4 reflex{};
    void scan(const char *sdp,uint32_t source,Endpoint4 check={}){
        for(auto p=sdp;p && *p;){
            char ip[64]{},kind[10]{};
            unsigned port=0;
            if(sscanf_s(p,"a=candidate:%*s 1 UDP %*u %63s %u typ %9s",ip,64u,&port,kind,10u)==3 &&
               port>=1024 && port<=65535){
                uint32_t v4=0;
                Byte v6[16]{};
                if(InetPtonA(AF_INET,ip,&v4)==1){
                    if(v4==source && !std::strcmp(kind,"host"))local={v4,port};
                    if(internetAddress(v4)){
                        global=publicV4=true;
                        if(!std::strcmp(kind,"srflx")){observed=v4;reflex={v4,port};}
                    }
                    if(check==Endpoint4{v4,port})duplicate=true;
                }else if(InetPtonA(AF_INET6,ip,v6)==1 && (v6[0]&0xe0)==0x20)global=true;
            }
            p=std::strstr(p,"\r\n");
            if(p)p+=2;
        }
    }
};
