"""Exercise the actual SP zone reset, first credits draw and row bounds in x86."""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile
from validate_secure_lan import compiler_environment

PRELUDE = r"""
#include <cassert>
#include <cstring>
#include <cstdint>
#include <string>
struct StringTable {int columnCount=11, rowCount=10; bool values=true;} data;
struct { const StringTable *stringTable; } creditsTable;
int creditsActiveRows, creditsTableRow, creditsRows[75], creditsLastUpdateTime;
bool creditsInputExhausted, creditsUnavailable, present=true;
int loads=0, notifications=0;
struct {struct {bool enabled=true;} current;} flag;
auto *ui_menuLvlNotify=&flag;
void Cbuf_AddText(int, const char *){++notifications;}
void StringTable_GetAsset(const char *p, decltype(creditsTable) *out){
    ++loads;assert(!strcmp(p,"credits_pc.csv"));out->stringTable=present?&data:nullptr;
}
unsigned Sys_Milliseconds(){return creditsLastUpdateTime+8;}
int CreditsSignedWord_SP(unsigned n){return (int)n;}
int CreditsSubtract_SP(int a,int b){return a-b;}
"""
CHECKS = r"""
int main(){
    static_assert(sizeof(void*)==4);
    struct Row {char text[1024]; unsigned char tail[16];} row;
    for(int n: {0,1,1022,1023,1024,1035,32768}){
        memset(&row, 0xc9, sizeof row);
        std::string s(n,char(0xc9));
        CreditsNormalizeText_SP(row.text,s.c_str());
        const size_t len=n<1023?n:1023;
        assert(strlen(row.text)==len);
        for(size_t i=0;i<len;++i)assert(row.text[i]=='E');
        for(auto b:row.tail)assert(b==0xc9);
    }
    CreditsNormalizeText_SP(row.text,nullptr);assert(!row.text[0]);
    UI_CreditsInit_SP();
    assert(!creditsTable.stringTable && !loads);
    draw(0,nullptr);assert(loads==1 && creditsTable.stringTable==&data);
    creditsActiveRows=3;draw(0,nullptr);assert(loads==1);
    present=false;UI_CreditsInit_SP();
    assert(!creditsTable.stringTable && !creditsActiveRows && loads==1);
    for(int i=0;i<64;++i)draw(0,nullptr);
    assert(notifications==1 && loads==2);
    present=true;data.columnCount=10;UI_CreditsInit_SP();draw(0,nullptr);
    assert(creditsUnavailable && notifications==2);
    data.columnCount=11;UI_CreditsInit_SP();draw(0,nullptr);
    assert(!creditsUnavailable && loads==4 && creditsTable.stringTable==&data);
}
"""


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("src", type=Path)
    cli.add_argument("--vcvars", type=Path)
    args = cli.parse_args()
    cpp = (args.src / "ui/ui_credits_sp.cpp").read_text(encoding="latin1")
    fragment = cpp[cpp.index("    void CreditsNormalizeText_SP"):cpp.index("void __cdecl UI_DrawCredits_SP")]
    draw = cpp[cpp.index("    (void)color;"):cpp.index("        int minY = 480;")]
    source = (PRELUDE + "namespace {\n" + fragment +
              "void draw(int localClientNum,const float *color){\n" + draw + "}\n}\n" + CHECKS)
    with tempfile.TemporaryDirectory() as tmp:
        wd = Path(tmp)
        env = compiler_environment(wd, args.vcvars)
        compiler = shutil.which("cl.exe", path=next(v for k,v in env.items() if k.upper()=="PATH"))
        if not compiler:
            raise RuntimeError("Win32 compiler missing")
        sample = wd / "credits.cpp"
        sample.write_text(source, encoding="utf-8")
        subprocess.run([compiler, "/nologo", "/O2", "/EHsc", "/UNDEBUG", sample], env=env, cwd=wd, check=True)
        subprocess.run([wd / "credits.exe"], cwd=wd, check=True, timeout=15)
        print("PASS x86 credits reset, lazy resolve, retry on new zone, bounds 0..32768")


if __name__ == "__main__":
    main()
