// Deterministic application framing tests. No sockets or game process.
#include "../../engine/overlay/src/client/bo1_game_filter.h"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace NexoLan::GameWire;
static unsigned checks;
#define CHECK(x) do { ++checks; if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::abort();} } while (false)

static bool command(const std::string &value,bool toHost,bool zm=false){
    const auto bytes=std::string(4,'\xff')+value;
    return allow(reinterpret_cast<const Byte *>(bytes.data()),unsigned(bytes.size()),toHost,zm);
}

static std::vector<Byte> chunk(bool toHost,bool ack,unsigned index,unsigned last,unsigned count){
    const unsigned pos=toHost?6:4;
    std::vector<Byte> result(pos+6+(ack?16:count));
    result[3]=ack?0xa0:0xc0;
    result[pos]=Byte(index);
    result[pos+1]=Byte(last);
    result[pos+2]=Byte(fragmentBytes & 255);
    result[pos+3]=Byte(fragmentBytes>>8);
    result[pos+4]=Byte(count&255);
    result[pos+5]=Byte(count>>8);
    return result;
}
int main(){
    using NexoLan::Endpoint;
    constexpr Endpoint host{0xc0000201u,3074};
    constexpr Endpoint guest{host.ip+1,host.port};
    CHECK(peerSlot(host,host,false,false));
    CHECK(peerSlot(guest,host,true,true));
    CHECK(!peerSlot(guest,host,false,false));
    CHECK(!peerSlot(host,host,true,false));
    CHECK(!peerSlot({host.ip+4,host.port},host,true,true));
    CHECK(!peerSlot({host.ip+1,host.port+1},host,true,true));
    CHECK(!peerSlot({0x0a000001u,host.port},host,true,false));

    const std::string user="\\name\\Player 1\\qport\\-21759\\clanAbbrev\\TEAM";
    CHECK(update(user.c_str(),false));
    CHECK(update("\\name\\NEXO",true));
    CHECK(!update("\\name\\Missing\\qport",false));
    CHECK(!update("\\name\\A\\NaMe\\B",true));
    CHECK(!update("\\name\\A\\Hostname\\computer",false));
    CHECK(!update(("N"+std::string(maxInfo,'a')).c_str(),false));
    CHECK(!update(("\\name\\"+std::string(NexoLan::maxName+1,'a')).c_str(),true));
    CHECK(!update(nullptr,false));
    for(bool zm:{false,true}){
        const std::string fields=user+"\\protocol\\1044\\challenge\\8611\\openblops_direct\\1\\openblops_mode\\"+
            (zm?"sp\\openblops_sp_anim\\4":"mp\\openblops_classes\\1\\nxp\\1");
        const auto request="connect \""+fields+"\"";
        CHECK(command(request,true,zm));
        CHECK(!command(request,false,zm));
        CHECK(!command(request,true,!zm));
        CHECK(!command(request.substr(0,request.size()-1),true,zm));
        CHECK(!command("connect \""+user+"\"",true,zm));
        CHECK(command("getchallenge 0",true,zm));
        CHECK(!command("getchallenge 0",false,zm));
        CHECK(command("challengeResponse -1234",false,zm));
        CHECK(command("connectResponse ",false,zm));
        CHECK(command("disconnect",false,zm));
        CHECK(command("disconnect EXE_DISCONNECTED",false,zm));
        CHECK(command("error\nEXE_BAD_CHALLENGE",false,zm));
        CHECK(command("loadingnewmap\nmp_array\ntdm",false,zm));
        CHECK(command("fastrestart",false,zm));
        for(const char *other:{"rcon","getinfo","getstatus","echo","print","unknown"}){
            CHECK(!command(other,false,zm));
            CHECK(!command(other,true,zm));
        }
    }
    CHECK(command("connectResponse \"\" obclasses1 nxp1",false,false));
    CHECK(command("obclasses\n"+std::string(24+960,0),true,false));
    CHECK(command("obclassAck\n"+std::string(24,0),false,false));
    CHECK(!command("obclasses\n"+std::string(24+960,0),true,true));
    CHECK(command("newClientState 1 2",false,true));
    CHECK(!command("newClientState 1 2",false,false));
    CHECK(command(std::string("v\0\1\0\1\2ab",8),true));
    CHECK(command(std::string("v\0\1\2\2ab",7),false));
    CHECK(!command(std::string("v\0\1\2\2a",6),false));

    const Byte minimum[15]={1};
    CHECK(allow(minimum,15,true,false));
    CHECK(allow(minimum,8,false,false));
    CHECK(!allow(minimum,7,false,false));
    CHECK(!allow(nullptr,0,false,false));
    for(bool toHost:{false,true}){
        for(bool ack:{false,true}){
            const unsigned capacity=toHost!=ack?clientBuffer:serverBuffer;
            const unsigned last=(capacity-1)/fragmentBytes;
            const unsigned rest=capacity-last*fragmentBytes;
            for(unsigned index=0;index<=last;++index){
                auto part=chunk(toHost,ack,index,last,index==last?rest:fragmentBytes);
                CHECK(allow(part.data(),unsigned(part.size()),toHost,false));
                CHECK(!allow(part.data(),unsigned(part.size()-1),toHost,false));
            }
            CHECK(!fragment(last,last,fragmentBytes,rest+1,capacity));
            CHECK(!fragment(1,0,fragmentBytes,1,capacity));
            CHECK(!fragment(0,last,fragmentBytes,5,capacity));
        }
    }
    std::printf("NEXO game wire: %u checks passed\n",checks);
}
