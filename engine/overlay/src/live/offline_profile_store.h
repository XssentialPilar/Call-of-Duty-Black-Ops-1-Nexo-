#pragma once
#include "live_stats_layout.h"
#include <Windows.h>
#include <wincrypt.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#pragma comment(lib,"Crypt32.lib")

// NEXO's Windows implementation of the engine's local profile store.
// Preserve the old .dat payload for read-only migration. Bind every new
// snapshot to the Windows account and to its MP or local CAC profile.
namespace openblops {
struct OfflineProfileSnapshot {
    static constexpr size_t NameBytes=64;
    static constexpr size_t PayloadBytes=3*STATS_BUFFER_SIZE+10*NameBytes;
    std::vector<unsigned char> bytes=std::vector<unsigned char>(PayloadBytes);
    unsigned char *Stats(size_t i){return bytes.data()+i*STATS_BUFFER_SIZE;}
    const unsigned char *Stats(size_t i) const{return bytes.data()+i*STATS_BUFFER_SIZE;}
    char *Name(size_t i){return reinterpret_cast<char*>(bytes.data()+3*STATS_BUFFER_SIZE+i*NameBytes);}
    const char *Name(size_t i) const{return reinterpret_cast<const char*>(bytes.data()+3*STATS_BUFFER_SIZE+i*NameBytes);}
};

class OfflineProfileStore {
public:
    enum class LoadResult { Fresh, Loaded, Unreadable };
    using Validator=bool (*)(OfflineProfileSnapshot &);
private:
    enum class State {Missing, Read, Valid, Damaged, Busy};
    using Snapshot=OfflineProfileSnapshot;
    static constexpr size_t Header=32, PlainBytes=Header+Snapshot::PayloadBytes+4;
    static constexpr size_t MaxBytes=PlainBytes+16384;
    using Bytes=std::vector<BYTE>;
    std::string old[2],paths[2],purpose;
    Bytes last;
    // Exact protected bytes of the last fully validated MP generations.
    // Never infer identity from a timestamp, file size or legacy checksum.
    Bytes verified[2];
    Validator validate=nullptr;
    uint32_t version=0,bits=0;
    uint64_t generation=0;
    int active=-1,copies=0;
    bool blocked=true;

    struct Handle {
        HANDLE f;
        bool close(){
            HANDLE h=f;f=INVALID_HANDLE_VALUE;
            return h!=INVALID_HANDLE_VALUE && CloseHandle(h);
        }
        ~Handle(){if(f!=INVALID_HANDLE_VALUE)CloseHandle(f);}
    };
    struct Protected {
        DATA_BLOB blob{};
        ~Protected(){
            if(blob.pbData){
                SecureZeroMemory(blob.pbData,blob.cbData);
                LocalFree(blob.pbData);
            }
        }
    };
    DATA_BLOB context() const{
        return {DWORD(purpose.size()),reinterpret_cast<BYTE*>(const_cast<char*>(purpose.data()))};
    }
    static uint32_t checksum(const BYTE *data){
        // Compatibility check for the legacy record. DPAPI authenticates
        // the full record and binds the profile on all new writes.
        uint32_t n=2166136261u;
        for(size_t i=0;i<PlainBytes-4;++i)n=(n^data[i])*16777619u;
        return n;
    }
    template<typename T> static T get(const BYTE *p){
        T n;std::memcpy(&n,p,sizeof n);return n;
    }
    template<typename T> static void put(BYTE *p,T n){std::memcpy(p,&n,sizeof n);}
    static bool namesValid(const Snapshot &s){
        if(s.bytes.size()!=Snapshot::PayloadBytes)return false;
        for(unsigned i=0;i<10;++i)if(!std::memchr(s.Name(i),0,Snapshot::NameBytes))return false;
        return true;
    }
    static State readRaw(const std::string &path,bool legacy,Bytes &raw){
        Handle file{CreateFileA(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,
            nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
        if(file.f==INVALID_HANDLE_VALUE){
            DWORD why=GetLastError();
            return why==ERROR_FILE_NOT_FOUND || why==ERROR_PATH_NOT_FOUND?State::Missing:State::Busy;
        }
        BY_HANDLE_FILE_INFORMATION info{};
        if(!GetFileInformationByHandle(file.f,&info) ||
           (info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))return State::Busy;
        const DWORD length=info.nFileSizeLow;
        if(info.nFileSizeHigh || !length || length>MaxBytes || (legacy && length!=PlainBytes))
            return State::Damaged;
        raw.resize(length);
        DWORD got=0;
        if(!ReadFile(file.f,raw.data(),length,&got,nullptr) || got!=length || !file.close())return State::Busy;
        return State::Read;
    }
    bool sameProtectedPair() const{
        if(copies!=2 || active<0 || verified[0].empty() || verified[1].empty())return false;
        Bytes raw;
        for(int i=0;i<2;++i)
            if(readRaw(paths[i],false,raw)!=State::Read || raw!=verified[i])return false;
        return true;
    }
    State read(const std::string &path,bool legacy,Snapshot &s,uint64_t &seq,Bytes *accepted=nullptr) const{
        Bytes raw;
        const State state=readRaw(path,legacy,raw);
        if(state!=State::Read)return state;
        const BYTE *data=raw.data();
        Protected open;
        if(!legacy){
            DATA_BLOB source{DWORD(raw.size()),raw.data()},entropy=context();
            if(!CryptUnprotectData(&source,nullptr,&entropy,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&open.blob) ||
               open.blob.cbData!=PlainBytes || !open.blob.pbData)return State::Damaged;
            data=open.blob.pbData;
        }
        if(std::memcmp(data,legacy?"OBMPPRF1":"NXMPPRF2",8) || get<uint32_t>(data+8)!=(legacy?1u:2u) ||
           get<uint32_t>(data+12)!=version || get<uint32_t>(data+16)!=bits ||
           get<uint32_t>(data+20)!=STATS_BUFFER_SIZE || get<uint32_t>(data+PlainBytes-4)!=checksum(data))
            return State::Damaged;
        seq=get<uint64_t>(data+24);
        if(!seq)return State::Damaged;
        std::memcpy(s.bytes.data(),data+Header,Snapshot::PayloadBytes);
        if(!namesValid(s) || (validate && !validate(s)))return State::Damaged;
        if(accepted && validate && !legacy)*accepted=std::move(raw);
        return State::Valid;
    }
    LoadResult latest(Snapshot &s){
        active=-1;generation=0;copies=0;
        for(auto &bytes:verified)bytes.clear();
        for(bool legacy:{false,true}){
            bool present=false;
            for(int i=0;i<2;++i){
                Snapshot candidate;
                uint64_t seq=0;
                State state=read(legacy?old[i]:paths[i],legacy,candidate,seq,&verified[i]);
                if(state==State::Busy)return LoadResult::Unreadable;
                if(state!=State::Missing)present=true;
                if(state!=State::Valid)continue;
                if(!legacy)++copies;
                if(seq==generation && s.bytes!=candidate.bytes)return LoadResult::Unreadable;
                if(seq>generation){generation=seq;active=i;s=std::move(candidate);}
            }
            if(active>=0)return LoadResult::Loaded;
            // Do not silently restore pre-migration values when protected
            // generations exist but cannot be opened by this Windows user.
            if(present)return LoadResult::Unreadable;
        }
        return LoadResult::Fresh;
    }
    bool publish(int target,const Snapshot &s,uint64_t seq){
        Bytes raw(PlainBytes);
        auto *p=raw.data();
        std::memcpy(p,"NXMPPRF2",8);
        put<uint32_t>(p+8,2);put(p+12,version);put(p+16,bits);
        put<uint32_t>(p+20,STATS_BUFFER_SIZE);put(p+24,seq);
        std::memcpy(p+Header,s.bytes.data(),s.bytes.size());
        put(p+PlainBytes-4,checksum(p));
        DATA_BLOB plain{DWORD(raw.size()),p},entropy=context();
        Protected encrypted;
        const bool sealed=CryptProtectData(&plain,L"NEXO BO1 MP",&entropy,nullptr,nullptr,
            CRYPTPROTECT_UI_FORBIDDEN,&encrypted.blob)!=FALSE;
        SecureZeroMemory(p,raw.size());
        if(!sealed || !encrypted.blob.cbData || encrypted.blob.cbData>MaxBytes)return false;
        const auto &path=paths[target];
        const auto temp=path+"."+std::to_string(GetCurrentProcessId())+"."+std::to_string(GetTickCount64())+".tmp";
        if(temp.size()>=MAX_PATH)return false;
        Handle file{CreateFileA(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr)};
        if(file.f==INVALID_HANDLE_VALUE)return false;
        DWORD done=0;
        const auto &b=encrypted.blob;
        bool ok=WriteFile(file.f,b.pbData,b.cbData,&done,nullptr) && done==b.cbData && FlushFileBuffers(file.f);
        ok=file.close() && ok;
        Snapshot check;
        uint64_t revision=0;
        Bytes accepted;
        if(!ok || read(temp,false,check,revision,&accepted)!=State::Valid || revision!=seq || check.bytes!=s.bytes ||
           !MoveFileExA(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
            DeleteFileA(temp.c_str());return false;
        }
        verified[target]=std::move(accepted);
        return true;
    }
public:
    LoadResult Load(const char *first,const char *second,uint32_t schemaVersion,uint32_t schemaBits,
                    Snapshot &s,Validator validator){
        *this=OfflineProfileStore{};
        if(!first || !second || !*first || !*second || !_stricmp(first,second))return LoadResult::Unreadable;
        old[0]=first;old[1]=second;
        for(int i=0;i<2;++i){
            paths[i]=old[i]+".nxp";
            if(paths[i].size()+5>=MAX_PATH)return LoadResult::Unreadable;
        }
        version=schemaVersion;bits=schemaBits;validate=validator;
        purpose="NEXO BO1/OfflineProfile/v2/"+old[0].substr(old[0].find_last_of("/\\")+1);
        Snapshot candidate;
        const auto status=latest(candidate);
        blocked=status==LoadResult::Unreadable;
        if(status==LoadResult::Loaded){last=candidate.bytes;s=std::move(candidate);}
        return status;
    }
    bool Save(const Snapshot &s){
        if(blocked || generation==UINT64_MAX || !namesValid(s))return false;
        if(copies==2 && last==s.bytes)return true;
        // Mode handoff and two clients on the same account must not commit
        // stale snapshots over a newer generation. Check again under the lock.
        const auto lock=paths[0]+".lock";
        Handle guard{CreateFileA(lock.c_str(),GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,
                                  FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
        if(guard.f==INVALID_HANDLE_VALUE)return false;
        // Keep both disk reads under the writer lock. Only elide redundant
        // DPAPI and DDL checks for an exact match of both protected blobs.
        // A change to either copy requires full recovery/conflict checks.
        if(!sameProtectedPair()){
            OfflineProfileStore current=*this;
            Snapshot disk;
            const auto status=current.latest(disk);
            if(status==LoadResult::Unreadable || current.generation!=generation ||
               (generation && last!=disk.bytes) || (copies && !current.copies))return false;
            active=current.active;copies=current.copies;
            for(int i=0;i<2;++i)verified[i]=std::move(current.verified[i]);
        }
        const int target=active==0?1:0;
        if(!publish(target,s,generation+1))return false;
        ++generation;active=target;last=s.bytes;
        // Fresh profile or read-only import. Seed a second protected copy
        // immediately. A failed mirror is retried on the next unchanged save.
        copies=(copies || publish(1-target,s,generation))?2:1;
        return true;
    }
};
}
