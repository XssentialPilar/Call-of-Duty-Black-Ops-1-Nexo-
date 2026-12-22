// Only the PC creating an Internet link can request a lease on its own router.
// The worker gets only candidate lines, no invitation keys.
namespace RoomPort {
#include "bo1_room_gateway.inl"
#include "bo1_room_igd.inl"

struct Socket {
    SOCKET fd=INVALID_SOCKET;
    ~Socket(){if(fd!=INVALID_SOCKET)closesocket(fd);}
    bool ready(unsigned ms)const{
        if(fd==INVALID_SOCKET)return false;
        fd_set set{};FD_SET(fd,&set);
        timeval tv{long(ms/1000),long(ms%1000)*1000};
        return select(0,&set,nullptr,nullptr,&tv)==1;
    }
};
struct Lease {
    HANDLE stop=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    HMODULE module=nullptr;
    std::atomic<PortState> state{PortState::Checking};
    std::atomic<uint64_t> expires{0};
    uint64_t start=GetTickCount64();
    Endpoint4 mapped{}; // written once before publishing Temporary
    std::string candidates;
    ~Lease(){if(stop)CloseHandle(stop);}
    bool closing(unsigned ms=0)const{return WaitForSingleObject(stop,ms)!=WAIT_TIMEOUT;}
};
struct Router {
    Lease &lease;
    Socket udp,ssdp;
    Request request;
    uint32_t gateway=0,observed=0;
    bool refused=false,olderGateway=false;
    Igd igd;
    enum Method { None, Pcp, Pmp, Upnp } method=None;
    ~Router(){
        try{
            if(method==Upnp)igd.remove(request);
            // PCP has a unique ownership nonce. NAT-PMP does not, so never
            // send a removal on that protocol without a confirmed allocation.
            else if(method==Pcp || (method==Pmp && request.duration))mapUdp(true);
        }catch(...){/* The finite lease is also a crash fallback. */}
    }
    bool route(){
        MIB_IPFORWARDROW row{};
        // Local routing table lookup only. No traffic is sent to this IP.
        if(GetBestRoute(htonl(0x01010101),0,&row)!=NO_ERROR || !lanAddress(row.dwForwardNextHop))return false;
        gateway=row.dwForwardNextHop;
        sockaddr_in peer{};peer.sin_family=AF_INET;peer.sin_port=htons(5351);peer.sin_addr.s_addr=gateway;
        udp.fd=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
        sockaddr_in local{};int size=sizeof local;
        if(udp.fd==INVALID_SOCKET || ::connect(udp.fd,reinterpret_cast<sockaddr*>(&peer),sizeof peer) ||
           getsockname(udp.fd,reinterpret_cast<sockaddr*>(&local),&size) || !lanAddress(local.sin_addr.s_addr))return false;
        MIB_IPFORWARDROW hop{};
        if(GetBestRoute(gateway,local.sin_addr.s_addr,&hop)!=NO_ERROR ||
           hop.dwForwardType!=MIB_IPROUTE_TYPE_DIRECT || hop.dwForwardIfIndex!=row.dwForwardIfIndex)return false;
        Candidates c;c.scan(lease.candidates.c_str(),local.sin_addr.s_addr);
        observed=c.observed;request.local=c.local;
        return request.local.port>=1024 && randomBytes(request.nonce,sizeof request.nonce);
    }
    void search(){
        ssdp.fd=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
        sockaddr_in src{};src.sin_family=AF_INET;src.sin_addr.s_addr=request.local.ip;
        DWORD ttl=1;
        if(ssdp.fd==INVALID_SOCKET || bind(ssdp.fd,reinterpret_cast<sockaddr*>(&src),sizeof src) ||
           setsockopt(ssdp.fd,IPPROTO_IP,IP_MULTICAST_IF,reinterpret_cast<const char*>(&src.sin_addr),sizeof src.sin_addr) ||
           setsockopt(ssdp.fd,IPPROTO_IP,IP_MULTICAST_TTL,reinterpret_cast<const char*>(&ttl),sizeof ttl))return;
        sockaddr_in dest{};dest.sin_family=AF_INET;dest.sin_port=htons(1900);
        auto ask=[&](uint32_t ip,const char *target,bool multicast){
            char host[INET_ADDRSTRLEN]{};
            if(!InetNtopA(AF_INET,&ip,host,sizeof host))return;
            dest.sin_addr.s_addr=ip;
            char query[240]{};
            const int length=std::snprintf(query,sizeof query,"M-SEARCH * HTTP/1.1\r\nHOST: %s:1900\r\n"
                "MAN: \"ssdp:discover\"\r\n%sST: %s\r\n\r\n",host,multicast?"MX: 1\r\n":"",target);
            if(length>0 && length<int(sizeof query))
                sendto(ssdp.fd,query,length,0,reinterpret_cast<sockaddr*>(&dest),sizeof dest);
        };
        // Some access points suppress multicast. Only the directly attached
        // gateway may supply a device description, even for multicast replies.
        ask(gateway,"upnp:rootdevice",false);
        for(auto target:{"urn:schemas-upnp-org:device:InternetGatewayDevice:1","upnp:rootdevice",
                         "urn:schemas-upnp-org:service:WANIPConnection:1","urn:schemas-upnp-org:service:WANPPPConnection:1"})
            ask(htonl(0xeffffffa),target,true);
    }
    Text location(){
        const auto until=(std::max)(GetTickCount64()+100,lease.start+1250);
        for(int i=0;i<32 && !lease.closing() && GetTickCount64()<until;++i){
            if(!ssdp.ready(60))continue;
            sockaddr_in from{};int size=sizeof from;
            char buf[4096]{};
            int n=recvfrom(ssdp.fd,buf,sizeof buf-1,0,reinterpret_cast<sockaddr*>(&from),&size);
            if(n<16 || from.sin_addr.s_addr!=gateway || _strnicmp(buf,"HTTP/1.1 200 ",13))continue;
            for(char *line=buf;line && *line;){
                char *end=std::strstr(line,"\r\n");
                if(!end)break;
                *end=0;
                if(!_strnicmp(line,"location:",9)){
                    line+=9;
                    while(*line==' ' || *line=='\t')++line;
                    while(end>line && (end[-1]==' ' || end[-1]=='\t'))--end;
                    Text candidate(line,end);
                    RouterUrl parsed;
                    if(candidate.find(L"http://")==0 && parsed.set(candidate,address(gateway)))return candidate;
                    break;
                }
                line=end+2;
            }
        }
        return {};
    }
    int exchange(const Byte *data,int length,Byte (&reply)[512],unsigned ms){
        if(::send(udp.fd,reinterpret_cast<const char*>(data),length,0)!=length || !udp.ready(ms))return 0;
        return recv(udp.fd,reinterpret_cast<char*>(reply),sizeof reply,0);
    }
    bool mapUdp(bool release){
        if(!request.local.port)return false; // zero could delete all NAT-PMP mappings
        Byte reply[512]{};
        for(int i=0;i<2 && (release || !lease.closing());++i){
            unsigned ms=release?125:(i?600:300);
            if(method==Pcp){
                Byte data[60];request.pcp(data,release);
                int n=exchange(data,sizeof data,reply,ms);
                if(release && n>=60 && reply[0]==2 && reply[1]==129 && !reply[3] &&
                   !std::memcmp(request.nonce,reply+24,12) && !Request::read32(reply+4))return true;
                if(!release && request.pcpResult(reply,n))return true;
                if(!release && n>=8 && reply[0]==0 && (reply[1]&128) && Request::read16(reply+2)==1){
                    olderGateway=true;return false;
                }
                if(!release && n>=24 && reply[0]==2 && reply[1]==129 && reply[3]){
                    // Respect policy errors. Only an unsupported MAP opcode
                    // may fall back to another advertised lease method.
                    refused=reply[3]!=4;
                    return false;
                }
            }else{
                Byte data[12];request.pmp(data,release);
                int n=exchange(data,sizeof data,reply,ms);
                if(release && n==16 && !reply[0] && reply[1]==129 && !Request::read16(reply+2) &&
                   Request::read16(reply+8)==request.local.port && !Request::read32(reply+12))return true;
                if(!release && request.pmpResult(reply,n))return true;
            }
        }
        return false;
    }
    bool createUdp(){
        if(lease.closing() || !request.local.port)return false;
        // MAP is also the PCP version probe (RFC 6887, Appendix A). Do not
        // require a separate ANNOUNCE exchange before asking for this port.
        method=Pcp;
        if(mapUdp(false))return true;
        if(refused){method=None;return false;}
        // A lost MAP reply may hide a live lease. Retract this nonce before
        // trying a different method. Never issue a wildcard deletion.
        if(!olderGateway)mapUdp(true);
        method=None;
        if(lease.closing())return false;
        Byte query[2]{},reply[512]{};
        const int n=exchange(query,sizeof query,reply,350);
        if(lease.closing())return false;
        if(n>=8 && !reply[0] && reply[1]==128 && Request::read16(reply+2)==2)refused=true;
        if(request.pmpAddress(reply,n) && (!observed || observed==request.external.ip)){
            method=Pmp;
            return mapUdp(false);
        }
        return false;
    }
    bool create(){
        if(!route() || lease.closing())return false;
        search();
        if(createUdp())return true;
        if(refused || method!=None || lease.closing())return false;
        auto url=location();
        if(url.empty() || lease.closing() || !igd.discover(gateway,url,request) || lease.closing() ||
           !igd.publicIp(request,observed) || lease.closing())return false;
        method=Upnp;
        return igd.update(request,false,lease.stop);
    }
    bool renew(){
        if(method!=Upnp)return mapUdp(false);
        return igd.publicIp(request,observed) && request.external.ip==lease.mapped.ip &&
               igd.update(request,true,lease.stop);
    }
    void run(){
        auto sent=GetTickCount64();
        if(!create() || !request.usable(observed) || lease.closing())return;
        lease.mapped=request.external;
        while(!lease.closing()){
            const auto expiry=sent+uint64_t(request.duration)*1000;
            if(GetTickCount64()>=expiry)return;
            lease.expires=expiry;
            lease.state=PortState::Temporary;
            if(lease.closing(request.duration*500))return;
            sent=GetTickCount64();
            if(!renew()){
                if(lease.closing(1500) || GetTickCount64()>=expiry || !renew())return;
            }
            if(!request.usable(observed) || !(request.external==lease.mapped))return;
        }
    }
};
void CALLBACK worker(PTP_CALLBACK_INSTANCE instance,void *context){
    std::unique_ptr<std::shared_ptr<Lease>> task(static_cast<std::shared_ptr<Lease>*>(context));
    auto &lease=**task;
    FreeLibraryWhenCallbackReturns(instance,lease.module);
    CallbackMayRunLong(instance);
    WSADATA wsa{};
    if(!WSAStartup(MAKEWORD(2,2),&wsa)){
        try{Router router{lease};router.run();}catch(...){}
        WSACleanup();
    }
    lease.state=PortState::Unconfirmed;
}
struct Owner {
    std::shared_ptr<Lease> job;
    bool started=false,global=false,publicV4=false,observed=false;
    Endpoint4 advertised{};
    ~Owner(){stop();}
    void stop(){
        if(job){SetEvent(job->stop);job.reset();}
        started=global=publicV4=observed=false;advertised={};
    }
    void begin(const char *lines){
        if(started)return;
        started=true;
        Candidates c;c.scan(lines,0);global=c.global;publicV4=c.publicV4;
        if(publicV4)return;
#ifdef NEXO_TEST_KEY
        // Socket regression tests never request a live router mapping.
        return;
#endif
        job=std::make_shared<Lease>();
        job->candidates=lines;
        auto context=std::make_unique<std::shared_ptr<Lease>>(job);
        if(!job->stop || !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
              reinterpret_cast<LPCWSTR>(&worker),&job->module)){job.reset();return;}
        if(TrySubmitThreadpoolCallback(worker,context.get(),nullptr))context.release();
        else{FreeLibrary(job->module);job.reset();}
    }
    PortState status()const{
        if(!started)return PortState::Direct;
        if(job){
            auto state=job->state.load();
            if(state==PortState::Checking && GetTickCount64()-job->start<4200)return state;
            if(state==PortState::Temporary && GetTickCount64()<job->expires)return state;
        }
        if(advertised.port)return PortState::Changed;
        return global || observed?PortState::Unconfirmed:PortState::LocalOnly;
    }
    bool needsDiscovery()const{return !publicV4 && status()!=PortState::Temporary;}
    void reflexive(const char *lines,char (&line)[128]){
        Candidates c;c.scan(lines,0);
        observed=false;
        char ip[INET_ADDRSTRLEN]{};
        if(c.reflex.port && InetNtopA(AF_INET,&c.reflex.ip,ip,INET_ADDRSTRLEN)){
            std::snprintf(line,sizeof line,"a=candidate:wan 1 UDP 1694498815 %s %u typ srflx\r\n",ip,c.reflex.port);
            observed=true;
        }
    }
    bool extra(const char *lines,char (&line)[128],Endpoint4 &used){
        begin(lines);
        observed=false;
        auto state=status();
        if(state==PortState::Checking)return false;
        if(state!=PortState::Temporary){
            if(job && job->state==PortState::Checking){SetEvent(job->stop);job.reset();}
            return true;
        }
        const auto endpoint=job->mapped;
        Candidates c;c.scan(lines,0,endpoint);
        if(c.duplicate)return true;
        char ip[INET_ADDRSTRLEN]{};
        if(!InetNtopA(AF_INET,&endpoint.ip,ip,INET_ADDRSTRLEN))return false;
        std::snprintf(line,sizeof line,"a=candidate:port 1 UDP 1694498815 %s %u typ srflx\r\n",ip,endpoint.port);
        used=endpoint;return true;
    }
};
}
