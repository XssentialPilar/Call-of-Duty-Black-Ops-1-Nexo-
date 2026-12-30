"""Exercise the same case conversion as UI_ToUpper in a Win32 build."""
import argparse
import json
from pathlib import Path
import re
import shutil
import struct
import subprocess
import tempfile
import unicodedata

from validate_secure_lan import compiler_environment

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "engine/overlay/src"

TEST = r"""
#include <ui/bo1_title_case.h>
#include <cassert>
#include <cstring>
#include <cstdio>
#include <cstdint>

static unsigned char legacy(unsigned char ch) {
    return ch>=0xe0 && ch<0xff && ch!=0xf7 ? ch-32 : ch;
}
static bool nativePair(unsigned char a, unsigned char b) {
    return a==0x82 && b=='q';
}
int main() {
    char text[1024];
    assert(!NexoCase::title(text,nullptr,false,legacy,nativePair) && !text[0]);
    NexoCase::title(text,"\xf3\xed\xf1",false,legacy,nativePair);
    assert(!strcmp(text,"\xd3\xcd\xd1"));
    NexoCase::title(text,"a\x82q",false,legacy,nativePair);
    assert(!strcmp(text,"A\x82q"));
    NexoCase::title(text,"^1luz^\1" "00BPaA^7 [{+activate}] ^Lfin^L",false,legacy,nativePair);
    assert(!strcmp(text,"^1LUZ^\1" "00BPaA^7 [{+activate}] ^LFIN^L"));
    for (const char *run: {"\xc3\xb3","\xe6\x97\xa5","\xf0\x9f\x8e\xae","^\1" "00BPaA","[{+reload}]"}) {
        for (int spare=0;spare<=int(strlen(run));++spare) {
            char src[1056];
            memset(src,'o',1023-spare);
            strcpy_s(src+1023-spare,sizeof src-1023+spare,run);
            auto n=NexoCase::title(text,src,false,legacy,nativePair);
            assert(n==(spare==strlen(run)?1023:1023-spare) && text[n]==0);
        }
    }
    char raw[5]={'x','y','z','q','!'};
    assert(NexoCase::title(raw,"abcdx",false,legacy,nativePair)==4 && !strcmp(raw,"ABCD"));
    assert(NexoCase::title(raw,"a^\1",false,legacy,nativePair)==1 && !strcmp(raw,"A"));
    FILE *file=nullptr;
    assert(!fopen_s(&file,"vectors.bin","rb"));
    uint32_t count=0, head[3];
    char input[8192],expected[1024];
    while (fread(head,sizeof(head),1,file)==1) {
        assert(head[0]<sizeof input && head[1]<sizeof expected);
        assert(fread(input,1,head[0],file)==head[0]);
        assert(fread(expected,1,head[1],file)==head[1]);
        input[head[0]]=0;
        expected[head[1]]=0;
        auto size=NexoCase::title(text,input,head[2]!=0,legacy,nativePair);
        if (size!=head[1] || memcmp(text,expected,size+1)) {
            fprintf(stderr,"Mismatch at vector %u\n",count);
            return 1;
        }
        ++count;
    }
    assert(feof(file));
    fclose(file);
    printf("PASS %u x86 uppercase vectors, icon banks, binds, fallback and boundaries\n",count);
}
"""


def expected(text, turkish):
    text = unicodedata.normalize("NFC", text)
    parts = re.split(r"(\[\{[^}]*\}\])", text)
    for i in range(0, len(parts), 2):
        if turkish:
            parts[i] = parts[i].replace("i", "İ")
        parts[i] = parts[i].upper()
    return "".join(parts)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--vcvars", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as temp:
        root = Path(temp)
        env = compiler_environment(root, args.vcvars)
        cl = shutil.which("cl.exe", path=next(v for k, v in env.items() if k.upper() == "PATH"))
        (root/"case.cpp").write_text("#include <initializer_list>\n" + TEST, encoding="ascii")
        subprocess.run([cl, "/nologo", "/std:c++20", "/EHsc", "/O2", "/UNDEBUG",
                        "/I", SOURCE, "case.cpp"], env=env, cwd=root, check=True)
        labels = []
        with (root/"vectors.bin").open("wb") as output:
            def add(label, value, tr=False):
                src = value.encode()
                dest = expected(value, tr).encode()
                if len(dest) > 1023:
                    dest = dest[:1023].decode("utf8", "ignore").encode()
                output.write(struct.pack("<III", len(src), len(dest), tr))
                output.write(src + dest)
                labels.append(label)

            for path in sorted((ROOT/"engine/text").rglob("*.json")):
                for key, text in json.loads(path.read_text(encoding="utf8")).items():
                    add(f"{path.name} {key}", text, path.stem=="tr")
            for char in range(192,384):
                value = chr(char)
                add(value, value)
                nfd = unicodedata.normalize("NFD", value)
                if nfd != value:
                    add(value+" (NFD)", nfd)
            for value in ("Precisión", "Misión", "acción", "Última", "español", "Óó", "O\u0301o\u0301",
                          "ÁÉÍÓÚÜÑ áéíóúüñ", "Straße", "Huế", "zażółć", "мишень", "ґіїє"):
                add(value, value)
            add("Turkish", "işlem ışık", True)
        result = subprocess.run([root/"case.exe"], cwd=root, stderr=subprocess.PIPE)
        if result.returncode:
            hit = re.search(rb"Mismatch at vector (\d+)", result.stderr)
            if hit:
                raise AssertionError(labels[int(hit[1])])
            raise RuntimeError(result.stderr)
        print(f"Checked {len(labels)} generated cases")


if __name__ == "__main__":
    main()
