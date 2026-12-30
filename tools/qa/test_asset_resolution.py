"""Compile the actual optional-zone, grid and turret code without starting BO1."""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile
from validate_secure_lan import compiler_environment

FIXTURE = r"""
#include <cassert>
#include <cstring>
#include <string>
#include <cstdio>
#define I_stricmp _stricmp
#define Com_sprintf sprintf_s
enum XAssetType { ASSET_TYPE_WEAPON, ASSET_TYPE_STRINGTABLE };
struct { struct { bool enabled=true; } current; } fast;
auto *useFastFile=&fast;
bool ready=true, exact=false, suffixed=false, grid=false, late=false;
int locks=0, warnings=0, calls=0;
constexpr int CRITSECT_DBHASH=1;
struct XAssetEntryPoolEntry {
    struct { int zoneIndex; struct { struct {void *data;} header; } asset; } entry;
} pool;
void Sys_EnterCriticalSection(int) { assert(!locks++); }
void Sys_LeaveCriticalSection(int) { assert(!--locks); }
bool Sys_IsDatabaseReady2() { assert(!locks); if(late)exact=true; return ready; }
XAssetEntryPoolEntry *DB_FindXAssetEntry(XAssetType type, const char *name) {
    assert(locks==1);
    if(type==ASSET_TYPE_STRINGTABLE)return grid?&pool:nullptr;
    if(!strcmp(name,"hind_rockets"))return exact?&pool:nullptr;
    if(!strcmp(name,"hind_rockets_mp"))return suffixed?&pool:nullptr;
    return nullptr;
}
int BG_FindWeaponIndexForName(const char*) { return 0; }
int G_GetWeaponIndexForName(char *name) {
    ++calls;
    return !strcmp(name,"hind_rockets_mp")?9:!strcmp(name,"hind_rockets")?5:0;
}
struct StringTable {int columnCount=8;} table;
union XAssetHeader {const StringTable *ptr;};
bool G_ExitAfterToolComplete(){return false;}
void StringTable_GetAsset(const char *, XAssetHeader *out){++calls;out->ptr=&table;}
const char *Dvar_GetString(const char *){return "mp_grid";}
int StringTable_LookupRowNumForValue(const StringTable *,int,const char *){return 0;}
const char *StringTable_GetColumnValueForRow(const StringTable *,int,int col){
    const char *values[]{"name","A1","I9","A", "A0","J1","I99","D5"};
    assert(col>=0 && col<8);
    return values[col];
}
bool gridPointStatus[9][9];
void Com_PrintWarning(int,const char *,...) {++warnings;}
"""
CHECKS = r"""
int main(){
    static_assert(sizeof(void*)==4);
    pool.entry.zoneIndex=1;pool.entry.asset.header.data=&pool;
    assert(!NexoTurretWeapon(nullptr) && !NexoTurretWeapon("none") && calls==0);
    suffixed=true;
#ifdef KISAK_MP
    assert(NexoTurretWeapon("hind_rockets")==9);
#else
    assert(NexoTurretWeapon("hind_rockets")==5);
#endif
    assert(NexoTurretWeapon("hind_rockets_mp")==9);
    exact=true;
    assert(NexoTurretWeapon("hind_rockets")==5);
    pool.entry.zoneIndex=0;
    assert(NexoZoneAbsent(ASSET_TYPE_WEAPON,"hind_rockets"));
    pool.entry.zoneIndex=1;pool.entry.asset.header.data=nullptr;
    assert(NexoZoneAbsent(ASSET_TYPE_WEAPON,"hind_rockets"));
    pool.entry.asset.header.data=&pool;
    exact=false;ready=false;
    assert(!NexoZoneAbsent(ASSET_TYPE_WEAPON,"hind_rockets"));
    ready=true;late=true;
    assert(!NexoZoneAbsent(ASSET_TYPE_WEAPON,"hind_rockets"));
    late=false;exact=false;fast.current.enabled=false;
    assert(!NexoZoneAbsent(ASSET_TYPE_WEAPON,"hind_rockets"));
    assert(NexoTurretWeapon("hind_rockets")==5);
    fast.current.enabled=true;
    calls=0;grid=true;CG_SetGridTable();
    assert(calls==1 && warnings==4 && gridPointStatus[0][0] && gridPointStatus[8][8] && gridPointStatus[3][4]);
    grid=false;CG_SetGridTable();
    for(auto &row:gridPointStatus)for(bool cell:row)assert(!cell);
    assert(calls==1 && locks==0);
}
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("src", type=Path)
    parser.add_argument("--vcvars", type=Path)
    args = parser.parse_args()
    src = args.src.resolve()
    catalog = (src / "database/nexo_zone_catalog.h").read_text(encoding="utf-8")
    turret = (src / "game/g_scr_vehicle.cpp").read_text(encoding="utf-8")
    compass = (src / "cgame/cg_compass.cpp").read_text(encoding="utf-8")
    fragments = [FIXTURE, catalog[catalog.index("inline bool NexoZoneHasAsset"):],
                 turret[turret.index("static int NexoTurretWeapon"):turret.index("int __cdecl VEH_GetSeatWeaponIndex")],
                 compass.split("void __cdecl CG_SetGridTable()", 1)[1].split("\n}", 1)[0], CHECKS]
    fragments[3] = "void __cdecl CG_SetGridTable()" + fragments[3] + "\n}\n"
    with tempfile.TemporaryDirectory() as tmp:
        wd = Path(tmp)
        env = compiler_environment(wd, args.vcvars)
        compiler = shutil.which("cl.exe", path=next(v for k, v in env.items() if k.upper() == "PATH"))
        assert compiler, "Win32 C++ compiler required"
        sample = wd / "catalog.cpp"
        sample.write_text("\n".join(fragments), encoding="utf-8")
        for mode in ["KISAK_SP", "KISAK_MP"]:
            binary = wd / (mode + ".exe")
            subprocess.run([compiler, "/nologo", "/O2", "/utf-8", "/std:c++20", "/EHsc", "/UNDEBUG",
                            f"/D{mode}", sample, f"/Fe:{binary}"], env=env, cwd=wd, check=True)
            subprocess.run([binary], cwd=wd, check=True, timeout=20)
            print(mode, "PASS linked zones, late completion, turret variant and compass reset")


if __name__ == "__main__":
    main()
