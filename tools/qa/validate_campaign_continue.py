"""Exercise the native Continue command without launching D3D or executing saved config.

Supply an expanded engine/src and, optionally, COPIES of a Vorkuta save and
its previous generation. The file checks are read-only; the command queue
and dvar calls are recorded instead of executing console commands.
"""
from pathlib import Path
import argparse
import shutil
import subprocess
import tempfile

from validate_secure_lan import compiler_environment


def method(source, signature):
    start = source.index(signature)
    return source[start:source.index("\n}", start) + 2]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("src", type=Path)
    parser.add_argument("--vorkuta-copies", nargs=2, type=Path)
    args = parser.parse_args()
    src = args.src.resolve()
    cl = (src / "client/cl_main.cpp").read_text(encoding="latin1")
    checkpoint = (src / "game_mp/g_checkpoint_sp.cpp").read_text(encoding="latin1")
    code = r"""
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <game_mp/bo1_checkpoint_disk.h>
#include <cassert>
#include <cstdarg>
#include <cstdio>
static int progress=2, skill=-1;
static const char* history="3300000000000000000000000";
static std::string queued, selected;
static checkpoint::disk::Paths paths(nullptr);
static checkpoint::disk::Saved coldSave;
static bool Com_IsMenuLevel(const char* level) {return !strcmp(level,"frontend");}
static bool Dvar_FindVar(const char* name) {return !strcmp(name,"mis_01") || !strcmp(name,"nexo_campaignSkill");}
static int Dvar_GetInt(const char* name) {assert(Dvar_FindVar(name));return !strcmp(name,"mis_01")?progress:skill;}
static const char* Dvar_GetString(const char* name) {return !strcmp(name,"mapname")?"frontend":history;}
static void Dvar_SetIntByName(const char* name,int val){assert(!strcmp(name,"nexo_campaignSkill"));skill=val;}
static void Dvar_SetStringByName(const char* name,const char* text){assert(!strcmp(name,"ui_load_level"));selected=text;}
static bool ReadDisk(int n,checkpoint::disk::Saved& out){return checkpoint::disk::Select(paths,n,out);}
static const char* va(const char* fmt,...){
    static char buffer[1024];
    va_list args;
    va_start(args,fmt);
    const int n=vsnprintf(buffer,sizeof(buffer),fmt,args);
    va_end(args);
    assert(n>=0 && n<int(sizeof(buffer)));
    return buffer;
}
static void Cbuf_AddText(int n,const char* text){assert(n==0);queued+=text;}
static void Com_Printf(int,const char* fmt,...) {
    va_list args;va_start(args,fmt);vprintf(fmt,args);va_end(args);
}
"""
    code += "\n".join([
        method(checkpoint, "bool G_CheckpointDiskResume_SP("),
        method(cl, "int CL_CampaignProgress_SP("),
        method(cl, "void __cdecl CL_LoadGameContinue_SP("),
    ])
    code += r"""
int main(int argc,char** argv) {
    auto check=[](int expected) {
        selected.clear();queued.clear();coldSave={};
        CL_LoadGameContinue_SP();
        assert(selected=="vorkuta" && skill==expected);
        assert(queued==std::string("set newgame_difficulty 0\n")+checkpoint::campaign::skills[expected]+"\nspmap vorkuta\n");
    };
    check(2); // Original profile, no checkpoint yet.
    for(int n=0;n<4;++n){skill=n;check(n);}
    progress=0;queued.clear();CL_LoadGameContinue_SP();assert(queued.empty());
    if(argc==3){
        progress=2;history="1100000000000000000000000";
        paths.current=argv[1];paths.previous=argv[2];
        for(int previous=0;previous<2;++previous) {
            skill=0;check(2);
            assert(coldSave.fromBackup==bool(previous) && !coldSave.image.empty());
            checkpoint::Image decoded; std::string error;
            assert(checkpoint::Decode(coldSave.image,coldSave.slot.identity,decoded,error));
            assert(checkpoint::Mask(decoded)==checkpoint::kAllSections);
            printf("Verified Vorkuta %s time=%u sections=%zu\n",previous?"backup":"current",decoded.time,decoded.sections.size());
            paths.current.clear();
        }
    }
}
"""
    with tempfile.TemporaryDirectory(prefix="nexo-continue-") as folder:
        work = Path(folder)
        env = compiler_environment(work, None)
        compiler = shutil.which("cl.exe", path=next(v for k, v in env.items() if k.upper() == "PATH"))
        (work / "continue.cpp").write_text(code, encoding="utf-8")
        subprocess.run([compiler, "/nologo", "/MD", "/O2", "/EHsc", "/std:c++20", "/UNDEBUG",
                        f"/I{src}", "/Fe:continue.exe", "continue.cpp", src / "game_mp/checkpoint_archive.cpp"],
                       cwd=work, env=env, check=True)
        copies = [p.resolve() for p in args.vorkuta_copies] if args.vorkuta_copies else []
        subprocess.run([work / "continue.exe", *copies], cwd=work, env=env, timeout=30, check=True)
    print("PASS native Continue command, migration and difficulty selection")


if __name__ == "__main__":
    main()
