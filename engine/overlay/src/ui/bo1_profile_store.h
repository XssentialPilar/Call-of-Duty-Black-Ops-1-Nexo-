#pragma once
#include <Windows.h>
#include <cstdio>
#include <cstring>
#include <cstddef>
#include <cstdint>

// MW3 split_profile_store.hpp: hash, separate generations and checked publication.
// One compact record contains all local profiles, avoiding partial party writes.
namespace bo1pad::store {
struct Stats {
    unsigned sessions, bestScore, kills, assists, deaths;
};
struct Snapshot {
    unsigned magic,version,mode,gen;
    Stats user[8];
    unsigned checksum;
};
static_assert(sizeof(Snapshot)==180);
inline unsigned hash(const Snapshot &s) {
    unsigned h=2166136261u;
    auto *p=reinterpret_cast<const unsigned char*>(&s);
    for(size_t i=0;i<offsetof(Snapshot,checksum);++i) h=(h^p[i])*16777619u;
    return h;
}
enum State {Valid,Absent,Corrupt,Busy};
struct Book {
    char path[2][MAX_PATH]{};
    Snapshot data{};
    int active=-1;
    bool writable=false;
    State read(int bank,Snapshot &out) const {
        HANDLE f=CreateFileA(path[bank],GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(f==INVALID_HANDLE_VALUE) return GetLastError()==ERROR_FILE_NOT_FOUND ? Absent : Busy;
        DWORD n=0; LARGE_INTEGER len{};
        bool ok=GetFileSizeEx(f,&len) && ReadFile(f,&out,sizeof out,&n,nullptr);
        CloseHandle(f);
        if(!ok) return Busy;
        return len.QuadPart==sizeof out && n==sizeof out && out.magic==data.magic && out.version==data.version &&
            out.mode==data.mode && out.gen && out.checksum==hash(out) ? Valid : Corrupt;
    }
    bool load(const char *home,unsigned mode) {
        *this=Book{};
        data.magic=0x3150344e;data.version=1;data.mode=mode;
        if(!home || !*home || mode>1) return false;
        char dir[MAX_PATH];
        if(snprintf(dir,sizeof dir,"%s\\profiles",home)>=MAX_PATH ||
            (!CreateDirectoryA(dir,nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS)) return false;
        bool damaged=false;
        for(int i=0;i<2;++i) {
            if(snprintf(path[i],MAX_PATH,"%s\\%s-%c.bin",dir,mode?"mp":"zm",'a'+i)>=MAX_PATH) return false;
            Snapshot s{};
            auto state=read(i,s);
            if(state==Busy) return false;
            if(state==Corrupt) damaged=true;
            if(state==Valid && (active<0 || s.gen>data.gen)) {active=i;data=s;}
        }
        return writable=(active>=0 || !damaged);
    }
    bool commit(Snapshot s) {
        if(!writable || data.gen==0xffffffffu) return false;
        int next=active==0 ? 1:0;
        s.gen=data.gen+1;
        s.checksum=hash(s);
        char tmp[MAX_PATH];
        if(snprintf(tmp,sizeof tmp,"%s.%lu.tmp",path[next],GetCurrentProcessId())>=MAX_PATH) return false;
        HANDLE f=CreateFileA(tmp,GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(f==INVALID_HANDLE_VALUE) return false;
        DWORD n=0;
        bool ok=WriteFile(f,&s,sizeof s,&n,nullptr) && n==sizeof s && FlushFileBuffers(f);
        if(!CloseHandle(f) || !ok || !MoveFileExA(tmp,path[next],MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) {
            DeleteFileA(tmp);return false;
        }
        Snapshot check{};
        if(read(next,check)!=Valid || memcmp(&s,&check,sizeof s)) return false;
        active=next;data=check;return true;
    }
};
}
