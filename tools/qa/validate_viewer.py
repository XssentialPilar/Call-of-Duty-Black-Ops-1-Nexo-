"""Exercise the reconstructed viewer without starting the game or reading profiles.

Usage: python tools/qa/validate_viewer.py <patched-engine>
Requires the x86 MSVC compiler. Engine callbacks use a small synthetic inventory,
two factions and a fake entity allocator to test selection and ownership.
"""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile


def section(text, start, end):
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


def snippets(root):
    cpp = (root / "src/ui/ui_viewer.cpp").read_text(encoding="utf-8")
    header = (root / "src/ui/ui_viewer.h").read_text(encoding="utf-8")
    capacities = section(header, "MAX_DOBJ_DRAW ", "NUM_CAMERA_OVERRIDES ")
    methods = (
        section(cpp, "DObj *__thiscall UIViewer::AllocDobj", "centity_s *__thiscall UIViewer::GetPlayerEntity")
        + section(cpp, "void __thiscall UIViewer::FreeDobjs", "int __thiscall UIViewer::GetLoadout")
        + section(cpp, "const WeaponVariantDef *__thiscall UIViewer::GetWeaponVariantDef", "const WeaponVariantDef *__thiscall UIViewer::AddWeaponXmodel")
        + section(cpp, "static constexpr int FIRST_FACTION_MODEL", "void __thiscall UIViewer::UpdatePlayerDObj")
        + section(cpp, "void __thiscall UIViewer::SetupStreamer", "void __cdecl UI_ViewerDraw")
    )
    return HARNESS.replace("/* capacities */", capacities).replace("/* methods */", methods)


HARNESS = r"""
#include <cassert>
#include <cstring>
#include <string>
#include <vector>
struct DObj { unsigned entnum; bool released; };
struct centity_s { struct { unsigned number; } nextState; };
static centity_s entities[2], spawned{{1024}};
static int frees, returns;
static centity_s *CG_GetEntity(int, int i) { assert(i >= 0 && i < 2); return &entities[i]; }
static centity_s *CG_Spawn(int) { return &spawned; }
static void CG_Free(int, unsigned number) { assert(number == 1024); ++returns; }
static unsigned DObjGetEntNum(DObj *obj) { return obj->entnum; }
static void DObjFree(DObj *obj) { assert(!obj->released); obj->released = true; ++frees; }

struct XModel { const char *name; };
struct WeaponDef { XModel **gunXModel, **worldModel; };
struct WeaponVariantDef { WeaponDef *weapDef = nullptr; };
struct itemInfo_t { const char *reference; int numAttachments[1]; };
static itemInfo_t item{"weapon", {6}};
static WeaponVariantDef variant;
static std::string lastWeapon;
enum { ATTACHMENT_DW = 5, ASSET_TYPE_XMODEL, ASSET_TYPE_WEAPON, SCRIPTINSTANCE_SERVER };
static bool BG_UnlockablesIsItemValidNotNull(int i) { assert(i >= 0 && i < 256); return i == 7; }
static itemInfo_t *BG_UnlockablesGetItemInfo(int i) { assert(i == 7); return &item; }
static int BG_UnlockablesGetItemAttachment(int, int i) { return i; }
static const char *BG_UnlockablesGetItemAttachmentRef(int, int i) {
    const char *refs[] = {"none", "a", "b", "c", "d", "dw"};
    assert(i >= 0 && i < 6);
    return refs[i];
}
static int BG_GetWeaponIndexForName(const char *name, int) {
    lastWeapon = name;
    return lastWeapon == "unknown_mp" ? 0 : 1;
}
static WeaponVariantDef *BG_GetWeaponVariantDef(int index) { assert(index == 1); return &variant; }

struct DObjModel_s { XModel *model; int boneName, ignoreCollision; };
struct XAssetHeader { XModel *model; WeaponVariantDef *weapon; };
static int I_strcmp(const char *a, const char *b) { return strcmp(a,b); }
static int I_stricmp(const char *a, const char *b) { return _stricmp(a,b); }
static const char *rows[][5] = {
    {"", "factions", "", "east", "west"},
    {"", "body", "standard_mp", "east_body", "west_body"},
    {"", "head", "head_id", "east_head", "west_head"},
    {"", "head_naked", "standard_mp", "east_naked", ""},
    {"", "headgear", "gear_id", "", "west_gear"},
    {"", "body", "unknown", "placeholder", ""},
};
struct StringTable {};
static int StringTable_RowCount(const StringTable *) { return 6; }
static int StringTable_ColumnCount(const StringTable *) { return 5; }
static const char *StringTable_GetColumnValueForRow(const StringTable *, int r, int c) { return rows[r][c]; }
static int StringTable_LookupRowNumForValue(const StringTable *, int c, const char *name) {
    assert(c == 1 && !strcmp(name, "factions")); return 0;
}
static int StringTable_LookupColumnNumForValue(const StringTable *, int r, const char *name) {
    for (int c = 0; c < 5; ++c)
        if (!strcmp(rows[r][c], name)) return c;
    return -1;
}
static const char *StringTable_Lookup(const StringTable *, int a, const char *type, int b, const char *name, int c) {
    for (auto &row : rows)
        if (!strcmp(row[a], type) && !strcmp(row[b], name)) return row[c];
    return "";
}
static XModel fixtureModel;
static std::vector<std::string> streamed;
static XAssetHeader DB_FindXAssetHeader(int, const char *name, bool, int) {
    assert(*name && !strstr(name, "_mp") && !strstr(name, "_id"));
    fixtureModel.name = name; return {&fixtureModel, nullptr};
}
static bool DB_IsXAssetDefault(int, const char *name) { return !strcmp(name, "placeholder"); }
static int SL_FindString(const char *, int) { return 27; }
static bool Sys_IsDatabaseReady2() { return true; }
static bool DB_IsZoneLoaded(const char *) { return true; }
static void GC_InitWeaponOptions() {}
static void R_StreamSetUIConfig(int) {}
static void R_Stream_ForceLoadModel(XModel *m, int) { streamed.emplace_back(m->name); }
static void DB_EnumXAssets(int, void (*callback)(XAssetHeader, void *), void *, int) {
    callback({}, nullptr);
    callback({nullptr, &variant}, nullptr);
}
void __cdecl ForceLoadWeapon(XAssetHeader, void *);
struct UIViewer {
    enum { /* capacities */ };
    struct WeaponParams { int weaponIndex, attachTopIndex, attachBottomIndex, attachTriggerIndex, attachMuzzleIndex; };
    bool inited = true, streamerInited = false, ingame = false;
    int nextDobj = 0, nDrawDobjs = 0;
    DObj objects[DOBJ_POOL_SIZE] = {};
    DObj *dobjsPool[DOBJ_POOL_SIZE] = {objects, objects+1};
    struct { DObj *dobj; } drawDobjs[MAX_DOBJ_DRAW] = {};
    const char *currentFaction = "east";
    const char *GetFaction() { return currentFaction; }
    StringTable table;
    const StringTable *bodyHeadTable = &table;
    DObj *AllocDobj(unsigned *);
    void FreeDobjs();
    void SetupStreamer();
    char AddBodyPart(const char *, const char *, DObjModel_s *, const char *);
    const WeaponVariantDef *GetWeaponVariantDef(const WeaponParams *);
};
/* methods */

int main() {
    UIViewer v;
    v.SetupStreamer();
    v.SetupStreamer();
    assert((streamed == std::vector<std::string>{"east_body", "west_body", "east_head", "west_head", "east_naked", "west_gear"}));
    DObjModel_s body{};
    assert(v.AddBodyPart("standard_mp", "body", &body, nullptr) && !strcmp(body.model->name, "east_body"));
    v.currentFaction = "west";
    assert(v.AddBodyPart("standard_mp", "body", &body, nullptr) && !strcmp(body.model->name, "west_body"));
    assert(v.AddBodyPart("gear_id", "headgear", &body, "J_HEAD") && body.boneName == 27);
    assert(!v.AddBodyPart(nullptr, "body", &body, nullptr));
    v.currentFaction = "east";
    assert(!v.AddBodyPart("unknown", "body", &body, nullptr));
    v.currentFaction = "missing";
    assert(!v.AddBodyPart("standard_mp", "body", &body, nullptr));

    UIViewer::WeaponParams p{7,0,0,0,0};
    assert(v.GetWeaponVariantDef(&p) == &variant && lastWeapon == "weapon_mp");
    p = {7,1,2,3,4};
    assert(v.GetWeaponVariantDef(&p) == &variant && lastWeapon == "weapon_a_b_c_d_mp");
    p.attachBottomIndex = 5;
    assert(v.GetWeaponVariantDef(&p) == &variant && lastWeapon == "weapondw_a_c_d_mp");
    p.attachBottomIndex = -1; assert(!v.GetWeaponVariantDef(&p));
    p.attachBottomIndex = 6; assert(!v.GetWeaponVariantDef(&p));
    p = {-2,0,0,0,0}; assert(!v.GetWeaponVariantDef(&p));
    p.weaponIndex = 256; assert(!v.GetWeaponVariantDef(&p));
    p.weaponIndex = 7; item.reference = "unknown"; assert(!v.GetWeaponVariantDef(&p));
    const std::string longName(68, 'a');
    item.reference = longName.c_str();
    assert(!v.GetWeaponVariantDef(&p) && lastWeapon == "unknown_mp");

    for (int cycle = 0; cycle < 1000; ++cycle) {
        unsigned number = 0;
        for (int i = 0; i < 2; ++i) {
            DObj *obj = v.AllocDobj(&number);
            assert(obj == &v.objects[i] && number == unsigned(i+1));
            *obj = {number, false};
            v.drawDobjs[v.nDrawDobjs++].dobj = obj;
        }
        assert(!v.AllocDobj(&number));
        v.FreeDobjs();
        v.FreeDobjs();
        assert(!v.nDrawDobjs && !v.drawDobjs[0].dobj && !v.drawDobjs[1].dobj);
    }
    assert(frees == 2000 && !returns);
    v.ingame = true;
    unsigned number = 0;
    DObj *obj = v.AllocDobj(&number);
    assert(obj && number == 1025 && spawned.nextState.number == 1024);
    *obj = {number, false};
    v.drawDobjs[v.nDrawDobjs++].dobj = obj;
    v.FreeDobjs();
    assert(frees == 2001 && returns == 1);
}
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("engine", type=Path)
    args = parser.parse_args()
    source = snippets(args.engine)
    vswhere = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    vs = subprocess.check_output([vswhere, "-latest", "-products", "*", "-requires",
                                  "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                                  "-property", "installationPath", "-utf8"], encoding="utf-8-sig").strip()
    vc = Path(vs) / "VC/Auxiliary/Build/vcvarsall.bat"
    if not vs or not vc.is_file():
        raise SystemExit("MSVC x86 tools are required.")
    with tempfile.TemporaryDirectory(prefix="nexo-viewer-") as tmp:
        work = Path(tmp)
        (work / "test.cpp").write_text(source, encoding="utf-8")
        (work / "verify.cmd").write_text(
            f'@echo off\ncall "{vc}" x86 >nul || exit /b 1\n'
            'cl /nologo /std:c++20 /utf-8 /EHsc /UNDEBUG /O2 /W4 /WX test.cpp\n',
            encoding="utf-8",
        )
        env = dict(os.environ, TEMP=tmp, TMP=tmp)
        subprocess.run(["cmd.exe", "/d", "/c", "verify.cmd"], cwd=work, env=env, check=True, timeout=60)
        subprocess.run([work / "test.exe"], cwd=work, env=env, check=True, timeout=15)
    print("Win32 viewer: faction models, attachments and 1,000 preview cycles passed.")


if __name__ == "__main__":
    main()
