"""Win32 isolated NEXO frame-stat regression tests, with fresh QA profiles only."""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile
from validate_secure_lan import compiler_environment


def transition_checks(src):
    """Exercise the actual pause, shutdown and handoff branches with deterministic I/O outcomes."""
    profile = (src / 'ui/bo1_progress.inl').read_text(encoding='latin1')
    local = (src / 'win32/bo1_local.inl').read_text(encoding='latin1')
    pause = profile[profile.index('        const bool stopped=unanimous()'):].split('\n    }\n}', 1)[0]
    exit_fn = local[local.index('void BO1_SaveExit()'):local.index('int BO1_DisplayHz()')]
    switch_fn = local[local.index('bool BO1_Switch()'):local.index('bool BO1_LoadingMode()')]
    return r"""
#define BO1_LOCAL_MODULES
#define KISAK_MP
#include <windows.h>
#include <cassert>
#include <cstdio>
namespace BO1Store { bool committed=true; }
namespace LocalModes {
struct State { LONG retiring,closing,owner,wanted,saved[2],bootGuard; char temporaryNames[8][17]; } state,*page=&state;
int me=0,other=1,requested=0;
bool pending=false,fail=false,retried=false,waitingForFocus=false;
DWORD pendingSince;
HANDLE wake[2]{},child=nullptr,parent=nullptr;
int read(LONG x){return x;}
bool spawn(){return true;}
void error(const char*){fail=true;}
void request(){++requested;}
}
namespace bo1pad {
int failures=0,calls=0;
void closeDevices(bool){}
void exportProfileNames(char (&dest)[8][17]){strcpy_s(dest[0],"SessionName");}
bool flushProfiles(){return ++calls>failures;}
void finishProfiles(){flushProfiles();}
}
bool BO1_Standby(){return false;}
bool BO1_SavePreferences(){return true;}
bool LiveStorage_OfflineStatsReady(int){return true;}
bool LiveStorage_SaveOfflineStats(int){return true;}
void BO1_Trace(const char*){}
void Com_WriteConfiguration(int){BO1Store::committed=true;}
int dvar_modifiedFlags;
#define Sleep(t) ((void)0)
#define SetEvent(x) ((void)0)
""" + exit_fn + switch_fn + r"""
namespace records{
DWORD retryAt,nextWrite,pauseSince;
bool dirty=true,inPause=false,checkpointed=false;
int flushes=0;
struct Worker{bool busy(){return false;}bool submit(int){return true;}} periodic;
int book;
void flush(){if(++flushes==1)retryAt=3650;else dirty=false;}
}
bool unanimous(){return true;}
struct Dvar{struct{int integer;}current;} paused{{1}},*sv_paused=&paused,*cl_paused=&paused;
struct Client{struct{struct{int pm_type;}ps;}snap;}clients[1]{};
void pauseAt(DWORD now){
""" + pause + r"""
}
int main(){
    using namespace LocalModes;
    pauseAt(0);pauseAt(650);
    assert(records::dirty && !records::checkpointed && records::flushes==1);
    pauseAt(3649);assert(records::flushes==1);
    pauseAt(3650);assert(!records::dirty && records::checkpointed && records::flushes==2);
    bo1pad::failures=4;bo1pad::calls=0;
    BO1_Switch();assert(fail && !pending && requested==0 && !state.temporaryNames[0][0]);
    bo1pad::failures=0;
    BO1_Switch();assert(!fail && pending && requested==1 && !strcmp(state.temporaryNames[0],"SessionName"));
    for(int retiring=0;retiring<2;++retiring){
        for(int failures=0;failures<=4;++failures){
            state={};me=retiring;other=1-me;state.retiring=retiring;
            bo1pad::failures=failures;bo1pad::calls=0;
            BO1_SaveExit();
            assert(state.saved[me]==(failures==4?-1:1));
            assert(bo1pad::calls<=4);
        }
    }
    puts("PASS pause retry, handoff gate, normal and retiring exit acknowledgments");
}
"""


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("src", type=Path)
    cli.add_argument("--vcvars", type=Path)
    args = cli.parse_args()
    test = Path(__file__).resolve().with_name("frame_stats.cpp")
    with tempfile.TemporaryDirectory() as tmp:
        wd = Path(tmp)
        env = compiler_environment(wd, args.vcvars)
        compiler = shutil.which("cl.exe", path=next(v for k, v in env.items() if k.upper() == "PATH"))
        if not compiler:
            raise RuntimeError("Win32 compiler missing")
        subprocess.run([compiler, "/nologo", "/O2", "/std:c++20", "/EHsc", "/UNDEBUG",
                        "/I", args.src.resolve(), test], env=env, cwd=wd, check=True)
        subprocess.run([wd / "frame_stats.exe"], cwd=wd, check=True, timeout=70)
        transitions = wd / "transitions.cpp"
        transitions.write_text(transition_checks(args.src.resolve()), encoding="utf8")
        subprocess.run([compiler, "/nologo", "/O2", "/EHsc", "/UNDEBUG", transitions],
                       env=env, cwd=wd, check=True)
        subprocess.run([wd / "transitions.exe"], cwd=wd, check=True, timeout=10)


if __name__ == "__main__":
    main()
