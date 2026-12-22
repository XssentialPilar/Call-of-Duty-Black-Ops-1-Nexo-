// Loopback only. No discovery, no access to the machine's actual router.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <iphlpapi.h>
#include <winhttp.h>
#include <shlwapi.h>
#include <xmllite.h>
#include <string>
#include <memory>
#include <atomic>
#include <cassert>
#include "bo1_p2p.h"
namespace NexoLan::Ice {
using Byte=unsigned char;
bool randomBytes(void*,unsigned){return false;}
#include "bo1_room_port.inl"
}
using namespace NexoLan::Ice;
using namespace NexoLan::Ice::RoomPort;
int main(int argc,char **argv){
    assert(argc==3);
    WSADATA wsa{};assert(!WSAStartup(MAKEWORD(2,2),&wsa));
    const uint32_t lan=htonl(0xc0a80102),wan=htonl(0x08080808),loop=htonl(INADDR_LOOPBACK);
    assert(lanAddress(lan) && !internetAddress(lan) && !internetAddress(htonl(0x64400001)) &&
           !internetAddress(loop) && !internetAddress(htonl(0x0a000001)) && internetAddress(wan));
    Request r{{lan,52001}};r.nonce[0]=34;
    Byte packet[60]{};r.pcp(packet,false);
    assert(packet[36]==17 && Request::read16(packet+40)==52001 && Request::read32(packet+4)==120);
    const Byte v4any[16]={0,0,0,0,0,0,0,0,0,0,255,255,0,0,0,0};
    assert(!std::memcmp(packet+44,v4any,sizeof v4any));
    packet[1]=129;Request::mapped(packet+44,wan);
    assert(!r.pcpResult(packet,59));
    packet[24]^=1;assert(!r.pcpResult(packet,60));packet[24]^=1;
    packet[36]=6;assert(!r.pcpResult(packet,60));packet[36]=17;
    assert(r.pcpResult(packet,60) && r.usable(wan) && !r.usable(lan));
    r.duration=0;assert(!r.usable(wan));r.duration=7200;assert(!r.usable(wan));
    RouterUrl url;
    assert(!url.set(L"http://127.0.0.1.example.net:8080/a",L"127.0.0.1"));
    assert(!url.set(L"http://127.0.0.1@other/a",L"127.0.0.1"));
    assert(!url.set(L"//other/a",L"127.0.0.1"));
    assert(url.set(L"http://127.0.0.1:8010/d/root.xml?query=/ignored",L"127.0.0.1"));
    assert(url.control(L"wan/control",L"",L"127.0.0.1") && url.port==8010 && url.path==L"/d/wan/control");
    assert(url.control(L"ctl",L"http://127.0.0.1:8030/base/",L"127.0.0.1") && url.port==8030 && url.path==L"/base/ctl");
    assert(url.control(L"/ctl",L"http://127.0.0.1:8040",L"127.0.0.1") && url.port==8040 && url.path==L"/ctl");
    assert(!url.control(L"/ctl",L"http://127.0.0.2:8080/",L"127.0.0.1"));
    for(auto bad:{L"//other/a",L"https://other/a",L"../ctl",L"http://127.0.0.1.other/a",L"bad\\path",L"%2e%2e/a"})
        assert(!url.control(bad,L"",L"127.0.0.1") && url.port==8040 && url.path==L"/ctl");
    Fields unsafe;
    assert(!unsafe.parse("<!DOCTYPE root [<!ENTITY e 'unsafe'>]><root>&e;</root>"));
    const char *lines="a=candidate:1 1 UDP 123 192.168.1.2 52001 typ host\r\n"
                      "a=candidate:2 1 UDP 123 8.8.8.8 52001 typ srflx\r\n";
    Candidates c;c.scan(lines,lan);assert(c.global && c.observed==wan && c.local==r.local);
    Owner owner;owner.started=true;owner.global=true;owner.job=std::make_shared<Lease>();
    char extra[128]{};Endpoint4 used{};
    assert(!owner.extra(lines,extra,used));
    owner.job->mapped={wan,52001};owner.job->expires=GetTickCount64()+30000;owner.job->state=PortState::Temporary;
    assert(owner.extra(lines,extra,used) && !extra[0] && !used.port);
    owner.job->mapped.port=53002;
    assert(owner.extra(lines,extra,used) && std::strstr(extra,"53002 typ srflx") && used.port==53002);
    owner.advertised=used;owner.job->expires=0;
    assert(owner.status()==PortState::Changed);
    auto signal=owner.job;owner.stop();assert(signal->closing() && owner.status()==PortState::Direct);
    owner.started=true;
    assert(owner.status()==PortState::LocalOnly && owner.needsDiscovery());
    owner.reflexive(lines,extra);
    assert(std::strstr(extra,"52001 typ srflx") && owner.status()==PortState::Unconfirmed);
    owner.reflexive("",extra);assert(owner.status()==PortState::LocalOnly);
    owner.publicV4=true;assert(!owner.needsDiscovery());owner.stop();
    for(int scenario=0;scenario<4;++scenario){
        Lease lease;Router router{lease};router.request.local=r.local;
        router.request.nonce[0]=Byte(34+scenario);
        router.udp.fd=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
        sockaddr_in dest{};dest.sin_family=AF_INET;dest.sin_addr.s_addr=loop;dest.sin_port=htons(u_short(atoi(argv[1])));
        assert(!::connect(router.udp.fd,reinterpret_cast<sockaddr*>(&dest),sizeof dest));
        if(scenario==2){
            assert(!router.createUdp() && router.refused && router.method==Router::None);
            continue;
        }
        if(scenario==3){
            SetEvent(lease.stop);
            assert(!router.createUdp() && router.method==Router::None);
            continue;
        }
        assert(router.createUdp() && router.request.usable(wan) && router.request.external.port==53002);
        assert(router.method==(scenario?Router::Pmp:Router::Pcp));
        assert(router.renew() && router.request.usable(wan));
    }
    for(auto mode:{L"normal",L"permanent",L"foreign",L"unsupported"}){
        Lease lease;Router router{lease};router.request=r;
        auto &igd=router.igd;
        const auto root=L"http://127.0.0.1:"+std::to_wstring(atoi(argv[2]))+L"/"+mode;
        assert(igd.discover(loop,root,r) && igd.publicIp(router.request,wan));
        router.method=Router::Upnp;
        const bool ok=igd.update(router.request,false,lease.stop);
        if(!std::wcscmp(mode,L"normal")){
            assert(ok && router.request.usable(wan));
            lease.mapped=router.request.external;
            assert(router.renew() && router.request.usable(wan));
        }else if(!std::wcscmp(mode,L"permanent"))assert(ok && !router.request.usable(wan));
        else assert(!ok);
    }
    WSACleanup();
    puts("PASS candidate selection, lease expiry, router filtering and cancellation");
}
