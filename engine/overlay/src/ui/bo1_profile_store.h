#pragma once
#include <Windows.h>
#include <algorithm>
#include <wincrypt.h>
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
// Keep legacy saves readable without replacing them. New generations use
// the current Windows user's DPAPI scope. Never fall back to an older
// plaintext generation when both protected copies are unreadable.
#pragma comment(lib,"Crypt32.lib")
struct Book {
    char path[2][MAX_PATH]{},legacy[2][MAX_PATH]{},lockPath[MAX_PATH]{};
    Snapshot data{},saved{};
    int active=-1;
    bool writable=false;
    State read(int bank,Snapshot &out,bool old=false) const {
        if(unsigned(bank)>=2)return Corrupt;
        return readFile(old?legacy[bank]:path[bank],out,old);
    }
    State readFile(const char *name,Snapshot &out,bool old) const {
        HANDLE f=CreateFileA(name,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(f==INVALID_HANDLE_VALUE) return GetLastError()==ERROR_FILE_NOT_FOUND ? Absent : Busy;
        DWORD n=0; LARGE_INTEGER len{};
        BYTE raw[4096]{};
        bool ok=GetFileSizeEx(f,&len) && ReadFile(f,raw,sizeof raw,&n,nullptr);
        CloseHandle(f);
        if(!ok)return Busy;
        if(!n || len.QuadPart!=n)return Corrupt;
        if(old){
            if(n!=sizeof out)return Corrupt;
            std::memcpy(&out,raw,n);
            SecureZeroMemory(raw,n);
        }else{
            DATA_BLOB cipher{n,raw},plain{};
            if(!CryptUnprotectData(&cipher,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&plain))return Corrupt;
            const bool exact=plain.cbData==sizeof out;
            if(exact)std::memcpy(&out,plain.pbData,sizeof out);
            SecureZeroMemory(plain.pbData,plain.cbData);
            LocalFree(plain.pbData);
            if(!exact)return Corrupt;
        }
        return out.magic==data.magic && out.version==data.version &&
            out.mode==data.mode && out.gen && out.checksum==hash(out) ? Valid : Corrupt;
    }
    bool latest(){
        active=-1;
        for(bool old:{false,true}){
            bool damaged=false;
            for(int i=0;i<2;i++){
                Snapshot s{};
                const State state=read(i,s,old);
                if(state==Busy)return false;
                if(state==Corrupt)damaged=true;
                if(state==Valid && active>=0 && s.gen==saved.gen && std::memcmp(&s,&saved,sizeof s))
                    return false; // conflicting checkpoints, preserve both
                if(state==Valid && (active<0 || s.gen>saved.gen)){active=i;saved=s;}
            }
            if(active>=0)return true;
            if(damaged)return false;
        }
        return saved.gen==0;
    }
    bool load(const char *home,unsigned mode){
        *this=Book{};
        data.magic=0x3150344e;data.version=1;data.mode=mode;
        saved=data;
        if(!home || !*home || mode>1)return false;
        char dir[MAX_PATH];
        if(snprintf(dir,sizeof dir,"%s\\profiles",home)>=MAX_PATH ||
            (!CreateDirectoryA(dir,nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS))return false;
        const char *tag=mode?"mp":"zm";
        if(snprintf(lockPath,MAX_PATH,"%s\\%s.lock",dir,tag)>=MAX_PATH)return false;
        for(int i=0;i<2;++i){
            if(snprintf(path[i],MAX_PATH,"%s\\%s-%c.nxp",dir,tag,'a'+i)>=MAX_PATH ||
               snprintf(legacy[i],MAX_PATH,"%s\\%s-%c.bin",dir,tag,'a'+i)>=MAX_PATH)return false;
        }
        writable=latest();
        if(writable)baseline=data=saved;
        return writable;
    }
    bool commit(Snapshot s){
        if(!writable || s.mode!=saved.mode || s.magic!=saved.magic || s.version!=saved.version)return false;
        struct Writer {
            HANDLE handle;
            ~Writer(){if(handle!=INVALID_HANDLE_VALUE)CloseHandle(handle);}
        } writer{CreateFileA(lockPath,GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr)};
        if(writer.handle==INVALID_HANDLE_VALUE)return false;
        Book current=*this;
        if(!current.latest() || current.saved.gen<saved.gen || current.saved.gen==0xffffffffu)return false;
        const auto &disk=current.saved;
        if(disk.gen==saved.gen && std::memcmp(&disk,&saved,sizeof disk))return false;
        // Apply only the growth since our last verified checkpoint. Another
        // process using the same Windows account may have saved in between.
        const Snapshot unmerged=s;
        auto sum=[](unsigned latest,unsigned base,unsigned now){
            unsigned gain=now>base?now-base:0;
            return gain>0xffffffffu-latest?0xffffffffu:latest+gain;
        };
        for(int i=0;i<8;i++){
            auto &v=s.user[i];const auto &d=disk.user[i];
            const auto &b=baseline.user[i];
            // A stale local snapshot must not lower the baseline and earn
            // its progress again on the next write.
            if(v.sessions<b.sessions || v.kills<b.kills || v.assists<b.assists ||
               v.deaths<b.deaths || v.bestScore<b.bestScore)return false;
            v.sessions=sum(d.sessions,b.sessions,v.sessions);
            v.kills=sum(d.kills,b.kills,v.kills);
            v.assists=sum(d.assists,b.assists,v.assists);
            v.deaths=sum(d.deaths,b.deaths,v.deaths);
            v.bestScore=(std::max)(v.bestScore,d.bestScore);
        }
        const int next=current.active==0?1:0;
        s.gen=disk.gen+1;s.checksum=hash(s);
        char tmp[MAX_PATH];
        if(snprintf(tmp,sizeof tmp,"%s.%lu.%llu.tmp",path[next],GetCurrentProcessId(),GetTickCount64())>=MAX_PATH)return false;
        DATA_BLOB plain{sizeof s,reinterpret_cast<BYTE*>(&s)},cipher{};
        if(!CryptProtectData(&plain,L"Nexo BO1",nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&cipher))return false;
        HANDLE f=CreateFileA(tmp,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        DWORD n=0;
        bool ok=f!=INVALID_HANDLE_VALUE && cipher.cbData<=4096 &&
            WriteFile(f,cipher.pbData,cipher.cbData,&n,nullptr) && n==cipher.cbData && FlushFileBuffers(f);
        LocalFree(cipher.pbData);
        if(f==INVALID_HANDLE_VALUE)return false;
        Snapshot check{};
        if(!CloseHandle(f) || !ok || readFile(tmp,check,false)!=Valid || memcmp(&s,&check,sizeof s) ||
           !MoveFileExA(tmp,path[next],MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
            DeleteFileA(tmp);return false;
        }
        // The verified temporary has already been published. If another
        // reader briefly blocks our final verification, preserve this exact
        // baseline for retry. Otherwise a later commit would add these same
        // increments a second time. Never adopt an unverified read buffer.
        active=next;saved=s;baseline=unmerged;data=unmerged;
        data.gen=baseline.gen=s.gen;
        data.checksum=baseline.checksum=hash(data);
        return read(next,check)==Valid && !memcmp(&s,&check,sizeof s);
    }
    Snapshot baseline{};
};
}
