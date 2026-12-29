#pragma once
#include <client/bo1_card_data.h>
#include <Windows.h>
#include <wincrypt.h>
#include <cstdio>
#pragma comment(lib,"Crypt32.lib")

namespace BO1CardStore {
using NexoLan::Cards::Wire;
struct Record {
    unsigned magic=0x3143584e, profile=0, revision=0;
    Wire bytes{};
};
static_assert(sizeof(Record)==364);
enum class Result { missing, valid, damaged, busy };

struct File {
    char path[2][MAX_PATH]{};
    unsigned id=0;
    int active=-1;
    Record base{};
    bool setup(const char *home,unsigned slot) {
        if(!home || !*home || slot>=8)return false;
        id=slot;
        for(int i=0;i<2;i++){
            int n=std::snprintf(path[i],MAX_PATH,"%s\\playercard-mp-%u.%c",home,slot+1,'a'+i);
            if(n<=0 || n>=MAX_PATH)return false;
        }
        return true;
    }
    Result read(const char *name,Record &r) const {
        HANDLE f=CreateFileA(name,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,
                             OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(f==INVALID_HANDLE_VALUE)return GetLastError()==ERROR_FILE_NOT_FOUND?Result::missing:Result::busy;
        BYTE raw[4096];
        DWORD n=0; LARGE_INTEGER len{};
        bool ok=GetFileSizeEx(f,&len) && ReadFile(f,raw,sizeof raw,&n,nullptr);
        CloseHandle(f);
        if(!ok)return Result::busy;
        if(!n || len.QuadPart!=n)return Result::damaged;
        DATA_BLOB encrypted{n,raw},plain{};
        if(!CryptUnprotectData(&encrypted,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&plain))
            return Result::damaged;
        const bool exact=plain.cbData==sizeof r;
        if(exact)std::memcpy(&r,plain.pbData,sizeof r);
        SecureZeroMemory(plain.pbData,plain.cbData);
        LocalFree(plain.pbData);
        return exact && r.magic==Record{}.magic && r.profile==id && r.revision &&
            NexoLan::Cards::valid(r.bytes)?Result::valid:Result::damaged;
    }
    Result load() {
        bool damaged=false;
        active=-1; base=Record{};
        for(int i=0;i<2;i++){
            Record r;
            const auto state=read(path[i],r);
            if(state==Result::busy)return state;
            if(state==Result::damaged)damaged=true;
            if(state==Result::valid && r.revision==base.revision && r.bytes!=base.bytes)return Result::damaged;
            if(state==Result::valid && r.revision>base.revision){active=i;base=r;}
        }
        if(active>=0)return Result::valid;
        return damaged?Result::damaged:Result::missing;
    }
    bool replace(int bank, Record &r) const {
        if(unsigned(bank)>=2 || !path[bank][0] || r.profile!=id || !r.revision ||
           r.magic!=Record{}.magic || !NexoLan::Cards::valid(r.bytes))return false;
        char tmp[MAX_PATH];
        int count=std::snprintf(tmp,sizeof tmp,"%s.%lu.%llu.tmp",path[bank],GetCurrentProcessId(),GetTickCount64());
        if(count<=0 || count>=MAX_PATH)return false;
        DATA_BLOB plain{sizeof r,reinterpret_cast<BYTE*>(&r)},cipher{};
        if(!CryptProtectData(&plain,L"NEXO BO1 Playercard",nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&cipher))
            return false;
        HANDLE f=CreateFileA(tmp,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        DWORD done=0;
        bool ok=f!=INVALID_HANDLE_VALUE && WriteFile(f,cipher.pbData,cipher.cbData,&done,nullptr) &&
            done==cipher.cbData && FlushFileBuffers(f);
        LocalFree(cipher.pbData);
        if(f==INVALID_HANDLE_VALUE)return false;
        ok=CloseHandle(f) && ok;
        Record check;
        ok=ok && read(tmp,check)==Result::valid && check.revision==r.revision && check.bytes==r.bytes &&
            MoveFileExA(tmp,path[bank],MOVEFILE_WRITE_THROUGH|MOVEFILE_REPLACE_EXISTING);
        if(!ok)DeleteFileA(tmp);
        return ok && read(path[bank],check)==Result::valid && check.revision==r.revision && check.bytes==r.bytes;
    }
    bool commit(const Wire &w) {
        if(!NexoLan::Cards::valid(w) || !path[0][0])return false;
        char lock[MAX_PATH];
        if(std::snprintf(lock,sizeof lock,"%s.lock",path[0])>=MAX_PATH)return false;
        struct Guard { HANDLE h; ~Guard(){if(h!=INVALID_HANDLE_VALUE) CloseHandle(h);} };
        Guard guard{CreateFileA(lock,GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,
                               FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,nullptr)};
        if(guard.h==INVALID_HANDLE_VALUE)return false;
        File current=*this;
        auto state=current.load();
        if(state==Result::damaged || state==Result::busy)return false;
        if(state==Result::valid && current.base.bytes==w){*this=current;return true;}
        // Never silently clobber an edit made by another running copy.
        if(current.base.revision!=base.revision || current.base.bytes!=base.bytes || base.revision==0xffffffffu)return false;
        Record next;
        next.profile=id; next.bytes=w; next.revision=base.revision+1;
        const int target=current.active==0?1:0;
        if(!replace(target,next))return false;
        base=next; active=target;
        // Both checked copies survive a torn write. Commit point is the first rename.
        replace(1-target,next);
        return true;
    }
};
}
