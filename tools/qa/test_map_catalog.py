"""Exercise the shipped per-map HUD registration and script help paths in x86."""
import argparse
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
from validate_secure_lan import compiler_environment

FIXTURE = r"""
#include <cassert>
#include <cstdio>
#include <cstring>
struct Material {int id;};
struct {struct {bool enabled=true;}current;} ff;
auto *useFastFile=&ff;
enum XAssetType {ASSET_TYPE_MATERIAL,ASSET_TYPE_RAWFILE};
Material linked{1},fallback{2},nextZone{3};
Material *loaded=&linked;
bool found=true,ready=true;
int reports=0,defaultCalls=0,loads=0,queries=0;
bool NexoZoneHasAsset(XAssetType,const char*){++queries;return found;}
bool NexoZoneAbsent(XAssetType t,const char* name){
    return useFastFile->current.enabled && ready && !NexoZoneHasAsset(t,name);
}
void Com_PrintWarning(int,const char *fmt,const char *name){
    assert(strstr(fmt,"Could not load material") && *name);
    ++reports;
}
Material *Material_RegisterHandle(const char *name,int track){
    assert(track==7);
    if(!*name){++defaultCalls;return &fallback;}
    ++loads;
    return loaded;
}
struct Info {int from=0,to=0;};
int marks=0,clears=0,adds=0;
void Hunk_CheckTempMemoryHighClear(){++marks;}
void Hunk_ClearTempMemoryHigh(){++clears;}
void Scr_AddSourceBuffer(int,int,char*,int,int){++adds;}
struct Scr_ScriptList {
    int numLines=3, selectedLine=-1;
    void AddFile(int,const char *path,Info* info){
        assert(!strcmp(path,"scriptdebugger/help.txt"));
        ++info->from;
        ++info->to;
    }
    void init(Info &info){
        int inst=0;
        const char *scriptWindowsNames[3]={"scriptdebugger/help.txt","alpha","zulu"};
        /*HELP*/
        assert(info.from==1 && !strcmp(scriptWindowsNames[info.from],"alpha"));
    }
};
"""

TEST = r"""
int main(){
    static_assert(sizeof(void*)==4);
    MapHud::Icon *all[]={/*ICONS*/};
    for(auto *icon:all){
        loaded=&linked;
        useFastFile->current.enabled=found=ready=true;
        icon->preload();
        assert(icon->get()==&linked && !icon->absent);
        int q=queries,l=loads,w=reports;
        for(int i=0;i<4096;++i)assert(icon->get()==&linked);
        assert(q==queries && l==loads && w==reports);
        found=false;
        icon->preload();
        assert(icon->absent && icon->material==&fallback && l==loads && w==reports);
        for(int i=0;i<4096;++i)assert(icon->get()==&fallback);
        assert(queries==q+2 && l==loads && reports==w+1);
        icon->preload();
        found=true;
        loaded=&nextZone;
        assert(icon->get()==&nextZone && reports==w+1 && loads==l+1);
        ready=found=false;
        icon->preload();
        assert(icon->get()==&nextZone && loads==l+2);
        ready=true;
        useFastFile->current.enabled=false;
        icon->preload();
        assert(icon->get()==&nextZone && loads==l+3);
    }
#ifdef KISAK_SP
    assert(!strcmp(MapHud::ammoCounterSingle.name,"ammo_counter_tesla"));
#else
    assert(!strcmp(MapHud::ammoCounterSingle.name,"ammo_counter_single"));
#endif
    for(int i=0;i<4;++i){
        found=(i==0);
        ready=(i!=1);
        useFastFile->current.enabled=(i!=2);
        int count=adds;
        Scr_ScriptList table;
        Info info;
        table.init(info);
        int available=i!=3;
        assert(table.numLines==2+available && info.to==available && adds==count+available);
        assert(table.selectedLine==available-1 && clears==marks && marks==adds);
    }
    printf("PASS x86 %u icon slots, late links, one warning on demand, loose files, zone reset, help present/pending/loose/absent\n",
           unsigned(sizeof all/sizeof *all));
}
"""


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("src", type=Path)
    cli.add_argument("--vcvars", type=Path)
    args = cli.parse_args()
    src = args.src.resolve()
    header = (src / "cgame_mp/cg_map_icons.h").read_text(encoding="latin1")
    hud = (src / "cgame_mp/cg_main_mp.cpp").read_text(encoding="latin1")
    debug = (src / "clientscript/cscr_debugger.cpp").read_text(encoding="latin1")
    members = sorted(set(re.findall(r"inline Icon (\w+)\{cgMedia\.", header)))
    if len(members) < 44:
        raise ValueError("incomplete map catalog")
    draws = "\n".join((src / p).read_text(encoding="latin1") for p in (
        'cgame/cg_ammocounter.cpp', 'cgame_mp/cg_compassfriendlies_mp.cpp',
        'cgame_mp/cg_newDraw_mp.cpp', 'cgame/cg_compass.cpp', 'cgame/cg_draw_indicators.cpp'))
    for key in members:
        if f"MapHud::{key}.preload();" not in hud or f"MapHud::{key}.get()" not in draws:
            raise ValueError(f"unbound {key}")
        if re.search(r"cgMedia\." + key + r"\b", draws + hud):
            raise ValueError(f"unguarded {key}")
    block = debug[debug.index("    // The optional help page"):debug.index("    for ( id =", debug.index("    // The optional help page"))]
    parts = [FIXTURE.replace("/*HELP*/", block),
             "struct {" + "".join(f"Material *{key};" for key in members) + "} cgMedia;",
             header[header.index("namespace MapHud"):],
             hud[hud.index("void MapHud::Icon::preload()"):hud.index("static Material *CG_MapCatalogIcon")],
             TEST.replace("/*ICONS*/", ",".join(f"&MapHud::{key}" for key in members))]
    with tempfile.TemporaryDirectory() as tmp:
        wd = Path(tmp)
        env = compiler_environment(wd, args.vcvars)
        compiler = shutil.which("cl.exe", path=next(v for k, v in env.items() if k.upper() == "PATH"))
        if not compiler:
            raise RuntimeError("Win32 compiler required")
        sample = wd / "icons.cpp"
        sample.write_text("\n".join(parts), encoding="utf-8")
        for mode in ["KISAK_SP", "KISAK_MP"]:
            subprocess.run([compiler, "/nologo", "/std:c++20", "/O2", "/EHsc", "/UNDEBUG",
                            "/D" + mode, sample], env=env, cwd=wd, check=True)
            subprocess.run([wd / "icons.exe"], env=env, cwd=wd, check=True, timeout=20)


if __name__ == "__main__":
    main()
