"""Replay real 1.3.12 and current LAN encoders through both local parsers.

Requires a non-shallow clone containing the v1.3.12 release commit and clang++.
This test compiles header-only codecs and does not open sockets or load BO1.
"""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
OLD = "758a653a9486bb12a7be3f34f5615a64f9ef0c51"
CLIENT = "engine/overlay/src/client"
TEST = r'''
#include <cassert>
#include "old/bo1_lan_protocol.h"
#include "current/bo1_lan_protocol.h"

template<class Sender, class Receiver>
void verify(bool zm){
    const auto peer=Sender::endpoint();
    auto host=Sender::host(zm);
    auto beacon=Sender::beacon(host,zm);
    auto request=Sender::query(peer,zm);
    auto roster=Sender::roster(host,zm);
    constexpr bool accept=Sender::release==Receiver::release;
    assert(Receiver::advertised(beacon,zm)==accept);
    assert(Receiver::requested(request,zm)==accept);
    assert(Receiver::listed(roster,zm)==accept);
}
'''
# Both independent types decode the exact bytes emitted by their counterpart.
CODEC = r'''
namespace BUILD{
using namespace BUILD_LAN;
struct Codec {
    static constexpr auto release=BUILD_VERSION::release;
    static Endpoint endpoint(){return {0xc0a80101u,3074};}
    static RoomInfo host(bool zm){
        RoomInfo h{};
        h.session=123;h.inLobby=true;
        h.server={endpoint(),"LAN ABCDEF01","mp_nuked","tdm",1};
        if(zm){
            std::strcpy(h.server.map,"zombie_theater");
            std::strcpy(h.server.mode,"zom");
        }
        std::strcpy(h.players[0].name,"Player");
        return h;
    }
    static auto beacon(const RoomInfo &h,bool zm){return encode(h.server,zm);}
    static auto query(Endpoint p,bool zm){return roomRequest(p,43,zm);}
    static auto roster(const RoomInfo &h,bool zm){
        RoomPacket reply{};
        assert(roomResponse(h,43,zm,reply));
        return reply;
    }
    static bool advertised(const auto &p,bool zm){
        Server result{};
        return decode(p.data(),p.size(),endpoint().ip,zm,result);
    }
    static bool requested(const auto &p,bool zm){
        Endpoint target{};
        return readRoomRequest(p.data(),p.size(),zm,target);
    }
    static bool listed(const auto &p,bool zm){
        bool closed=false;
        RoomInfo view{};
        return readRoomResponse(p.data(),p.size(),zm,endpoint(),43,view,closed);
    }
};
}
'''
MAIN = r'''
int main(){
    static_assert(old::Codec::release==0x01030c00u && current::Codec::release!=old::Codec::release);
    static_assert(old_LAN::discoveryPort!=current_LAN::discoveryPort && old_LAN::group!=current_LAN::group);
    for(bool zm:{false,true}){
        verify<old::Codec,old::Codec>(zm);
        verify<current::Codec,current::Codec>(zm);
        verify<old::Codec,current::Codec>(zm);
        verify<current::Codec,old::Codec>(zm);
    }
    std::puts("PASS MP and ZM LAN discovery, IP and roster in both directions, 1.3.12 vs current");
}
'''


def main():
    with tempfile.TemporaryDirectory(prefix="nexo-compat-") as tmp:
        work = Path(tmp)
        code = TEST
        for version in ("old", "current"):
            (work / version).mkdir()
            for name in ("bo1_network_version.h", "bo1_lan_protocol.h"):
                path = f"{CLIENT}/{name}"
                data = (subprocess.check_output(["git", "show", f"{OLD}:{path}"], cwd=ROOT)
                        if version == "old" else (ROOT / path).read_bytes())
                # Give only the C++ namespaces unique names to prevent ODR collisions.
                data = data.replace(b"NexoLan", f"{version}_LAN".encode())
                data = data.replace(b"NexoVersion", f"{version}_VERSION".encode())
                (work / version / name).write_bytes(data)
            code += CODEC.replace("BUILD", version)
        (work / "check.cpp").write_text(code + MAIN, encoding="utf-8")
        exe = work / "check.exe"
        subprocess.run(["clang++", "-std=c++20", "-UNDEBUG", "check.cpp", "-o", exe], cwd=work, check=True)
        subprocess.run([exe], cwd=work, check=True, timeout=10)


if __name__ == "__main__":
    main()
