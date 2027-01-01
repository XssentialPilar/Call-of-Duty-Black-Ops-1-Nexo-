"""Compile the release code paths without touching a game installation.

Exercise the material chosen for world-space revives and the runtime error
sink. The stand-ins represent the renderer's material table, not GPU output.
"""
import argparse
import shutil
import subprocess
import tempfile
from pathlib import Path

from validate_secure_lan import compiler_environment


def between(source, begin, end):
    start = source.index(begin)
    return source[start:source.index(end, start)]


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("src", type=Path)
    src = cli.parse_args().src.resolve()
    sampling = (src/"gfx_d3d/bo1_sampling.inl").read_text(encoding="latin1")
    local = (src/"win32/bo1_local.inl").read_text(encoding="latin1")
    server = (src/"client_mp/sv_client_mp.cpp").read_text(encoding="latin1")
    driver = r"""
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <client/bo1_lan_protocol.h>
#include <win32/bo1_hud/revive.inc>
namespace fs = std::filesystem;
static bool N4_BackgroundTest(){return false;}
static const char *BO1_Home(){return ".";}
static void BO1_Trace(const char *){assert(false);}
static constexpr int NA_LOOPBACK=3,seatCount=8,hudVariants=5;
struct client_t {
    bool bIsTestClient=false,bIsDemoClient=false;
    struct {struct {struct {int type=NA_LOOPBACK;} remoteAddress;} netchan;} header;
};
struct Image {const char *name;};
struct MaterialTextureDef {int semantic; struct { Image *image; }u;};
struct Material {struct {const char* name;}info;int textureCount;MaterialTextureDef *textureTable;int technique;};
namespace LocalLanguage {enum Kind {Game}; int ui=0; int current(Kind){return ui;}}
static int requested=-1;
static bool missing=false;
static const char *hudNames[]={"","","waypoint_revive"};
static Image replacement={"replacement"};
static MaterialTextureDef table={0,{&replacement}};
static Material master={{"white"},1,&table,42};
static Material *readSeat(int index,int size){
    assert(size==0);
    requested=index;
    return missing?nullptr:&master;
}
"""
    driver += between(sampling, "static bool isRevive(", "static const Material *sizedHud(")
    driver += between(local, "void BO1_Emergency(", "\n#endif\nvoid BO1_Trace(")
    driver += between(server, "static bool SV_LocalProfileSpelling(", "\n#endif")
    driver += r"""
int main(){
    Image source={"waypoint_revive"};
    MaterialTextureDef original={1,{&source}};
    Material mat={{"world"},1,&original,77};
    constexpr int expected[]={2,5,5,6,6,7,4,2,12,11,14,15,-1,15,8,10,9,13,16,4};
    for(int round=0;round!=2;round++)for(int id=0;id<20;id++){
        LocalLanguage::ui=id;
        requested=-1;
        const auto *result=worldWaypoint(&mat);
        if(expected[id]<0){assert(result==&mat && requested==-1);continue;}
        assert(requested==seatCount+expected[id]*hudVariants+hudVariants-1);
        assert(result!=&mat && result->technique==77 && result->textureTable->u.image==&replacement);
        assert(result->textureTable->semantic==original.semantic && original.u.image==&source);
    }
    source.name="other";assert(worldWaypoint(&mat)==&mat);
    mat.info.name="WAYPOINT_REVIVE";assert(worldWaypoint(&mat)!=&mat);
    missing=true;assert(worldWaypoint(&mat)==&mat);
    assert(worldWaypoint(nullptr)==nullptr);
    client_t cl{};
    for(const auto *s:{"Q_8","Q-7","Player_16","_A_"})assert(SV_LocalProfileSpelling(&cl,s));
    for(const auto *s:{"Q-","---","ABCDEFGHIJKLMNOPQ","A.B","Q 7","A;B","A^7"})assert(!SV_LocalProfileSpelling(&cl,s));
    cl.header.netchan.remoteAddress.type=4;
    assert(!SV_LocalProfileSpelling(&cl,"Q_8"));
    BO1_Emergency(nullptr);
    BO1_Emergency("");
    assert(!fs::exists("Registros"));
    for(int i=0;i<100;++i)BO1_Emergency("profile-name-rejected");
#ifdef KISAK_SP
    fs::path path="Registros/emergencia-sp.log";
#else
    fs::path path="Registros/emergencia-mp.log";
#endif
    assert(fs::exists(path));
    std::ifstream in(path);std::string line;
    assert(std::getline(in,line) && line.substr(20)=="profile-name-rejected");
    assert(!std::getline(in,line));
    in.close();
    fs::resize_file(path, 65536);
    Sleep(1050);
    BO1_Emergency("checkpoint-invalid");
    assert(fs::file_size(path.string()+".bak")==65536);
    std::ifstream rotated(path);
    assert(std::getline(rotated,line) && line.substr(20)=="checkpoint-invalid");
    assert(!std::getline(rotated,line));
    rotated.close();
    Sleep(1050);
    BO1_Emergency("not-a-code\nmore text");
    std::ifstream redacted(path);
    assert(std::getline(redacted,line) && line.substr(20)=="checkpoint-invalid");
    assert(std::getline(redacted,line) && line.substr(20)=="internal-error");
    assert(!std::getline(redacted,line));
    redacted.close();
    fs::create_hard_link(path,"alias.log");
    const auto originalSize=fs::file_size(path);
    Sleep(1050);
    BO1_Emergency("engine-drop");
    assert(fs::file_size("alias.log")==originalSize && fs::hard_link_count(path)==2);
    std::puts("PASS diagnostic code allowlist and multi-link file guard");
    printf("PASS world markers, alias validation, deduplication and rotation of %s\n",
           path.filename().string().c_str());
}
"""
    with tempfile.TemporaryDirectory(prefix="bo1-runtime-") as folder:
        root = Path(folder)
        env = compiler_environment(root, None)
        exe = shutil.which("cl.exe", path=next(v for k,v in env.items() if k.upper()=="PATH"))
        (root/"runtime.cpp").write_text(driver, encoding="utf-8")
        for mode, flags in (("sp", ["/DKISAK_SP"]), ("mp", [])):
            sandbox = root / mode
            sandbox.mkdir()
            subprocess.run([exe, "/nologo", "/std:c++20", "/O2", "/EHsc", *flags,
                            f"/I{src}", "runtime.cpp"], cwd=root, env=env, check=True)
            subprocess.run([root/"runtime.exe"], cwd=sandbox, env=env, check=True, timeout=10)


if __name__ == "__main__":
    main()
