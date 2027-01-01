#pragma once
// This header is for the PC launcher only. No process enumeration, drivers,
// network reputation service or heuristics about software on a player's PC.
#include <bcrypt.h>
#include "bo1_private_images.h"
#include "bo1_loader_policy.h"

namespace NexoImages {
inline constexpr const wchar_t *names[]={
    L"BO1-Story.dll", L"BO1-Multiplayer.dll", L"steam_api.dll",
    L"msvcp140.dll", L"vcruntime140.dll", L"BO1-Pads\\SDL3.dll",
#ifndef NEXO_NATIVE_AUDIO_ONLY
    L"bo1_audio_hook_x86.dll", L"bo1_spatial_daemon_x64.exe", L"libmysofa.dll",
#endif
    L"BO1-Languages.dll"
};
constexpr size_t providerIndex=sizeof(names)/sizeof(names[0])-1;
#ifdef NEXO_NATIVE_AUDIO_ONLY
constexpr size_t tagSize=sizeof("NEXO-LOCAL-NATIVE-01")-1;
constexpr bool externalRenderer=false;
#else
constexpr size_t tagSize=sizeof("NEXO-LOCAL-IMAGES-02")-1;
constexpr bool externalRenderer=true;
#endif
static_assert(sizeof imageTable==tagSize + (sizeof(names)/sizeof(names[0]))*32);

// Validate the opened object, not a pathname checked before the open. Holding
// the directories without FILE_SHARE_DELETE also pins the names traversed
// again by LoadLibraryExW, including the late load of BO1-Pads\SDL3.dll.
class PinnedPath {
    HANDLE handle=INVALID_HANDLE_VALUE;
public:
    PinnedPath()=default;
    PinnedPath(const PinnedPath&)=delete;
    PinnedPath &operator=(const PinnedPath&)=delete;
    ~PinnedPath(){if(handle!=INVALID_HANDLE_VALUE)CloseHandle(handle);}
    bool open(const wchar_t *path,bool directory){
        if(handle!=INVALID_HANDLE_VALUE)return false;
        handle=CreateFileW(path,directory?FILE_TRAVERSE|FILE_READ_ATTRIBUTES:GENERIC_READ,
            directory?FILE_SHARE_READ|FILE_SHARE_WRITE:FILE_SHARE_READ,
            nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|
                (directory?FILE_FLAG_BACKUP_SEMANTICS:FILE_FLAG_SEQUENTIAL_SCAN),nullptr);
        BY_HANDLE_FILE_INFORMATION info{};
        return handle!=INVALID_HANDLE_VALUE && GetFileType(handle)==FILE_TYPE_DISK &&
            GetFileInformationByHandle(handle,&info) &&
            !(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT) &&
            !!(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)==directory;
    }
    HANDLE get()const{return handle;}
    bool loaded(HMODULE module)const{
        wchar_t path[MAX_PATH]{};
        const DWORD n=module?GetModuleFileNameW(module,path,MAX_PATH):0;
        BY_HANDLE_FILE_INFORMATION expected{},actual{};
        PinnedPath resolved;
        return n && n<MAX_PATH && resolved.open(path,false) &&
            GetFileInformationByHandle(handle,&expected) &&
            GetFileInformationByHandle(resolved.get(),&actual) &&
            expected.dwVolumeSerialNumber==actual.dwVolumeSerialNumber &&
            expected.nFileIndexHigh==actual.nFileIndexHigh &&
            expected.nFileIndexLow==actual.nFileIndexLow;
    }
};

class VerifiedFiles {
    PinnedPath modules,pads;
    PinnedPath files[(sizeof(names)/sizeof(names[0]))]{};
    HMODULE cng=nullptr;
    BCRYPT_ALG_HANDLE sha=nullptr;
    decltype(&BCryptCloseAlgorithmProvider) closeAlg=nullptr;
    decltype(&BCryptCreateHash) beginHash=nullptr;
    decltype(&BCryptHashData) updateHash=nullptr;
    decltype(&BCryptFinishHash) finishHash=nullptr;
    decltype(&BCryptDestroyHash) closeHash=nullptr;

    bool matches(HANDLE file,const unsigned char *expected) const {
        BCRYPT_HASH_HANDLE hash=nullptr;
        if(beginHash(sha,&hash,nullptr,0,nullptr,0,0)<0)return false;
        unsigned char block[32768],digest[32];
        DWORD length=0;
        bool ok=false;
        while(ReadFile(file,block,sizeof block,&length,nullptr)){
            if(!length){
                ok=finishHash(hash,digest,sizeof digest,0)>=0 &&
                   !std::memcmp(expected,digest,sizeof digest);
                break;
            }
            if(updateHash(hash,block,length,0)<0)break;
        }
        closeHash(hash);
        return ok;
    }
public:
    bool spatialOK=externalRenderer, languagesOK=true;
    VerifiedFiles()=default;
    VerifiedFiles(const VerifiedFiles&)=delete;
    VerifiedFiles &operator=(const VerifiedFiles&)=delete;
    ~VerifiedFiles(){
        if(sha && closeAlg)closeAlg(sha,0);
        if(cng)FreeLibrary(cng);
    }
    // Load exactly the verified runtime dependencies before either engine.
    // Their transitive imports may only come from already loaded modules or
    // System32. Never add the private directory to the loader's search path.
    bool loadRuntime(const wchar_t *directory)const{
        constexpr size_t order[]={4,3,2}; // vcruntime, msvcp, Steam
        for(const auto index:order){
            wchar_t path[MAX_PATH]{};
            if(_snwprintf_s(path,MAX_PATH,_TRUNCATE,L"%s\\%s",directory,names[index])<0)return false;
            HMODULE existing=GetModuleHandleW(names[index]);
            if(existing && !files[index].loaded(existing))return false;
            if(!files[index].loaded(LoadLibraryExW(path,nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32)))return false;
        }
        return true;
    }
    bool open(const wchar_t *directory){
        wchar_t subdir[MAX_PATH]{};
        if(!modules.open(directory,true) ||
           _snwprintf_s(subdir,MAX_PATH,_TRUNCATE,L"%s\\BO1-Pads",directory)<0 ||
           !pads.open(subdir,true))return false;
        cng=LoadLibraryExW(L"bcrypt.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!cng)return false;
        auto openAlg=reinterpret_cast<decltype(&BCryptOpenAlgorithmProvider)>(
            GetProcAddress(cng,"BCryptOpenAlgorithmProvider"));
        closeAlg=reinterpret_cast<decltype(closeAlg)>(GetProcAddress(cng,"BCryptCloseAlgorithmProvider"));
        beginHash=reinterpret_cast<decltype(beginHash)>(GetProcAddress(cng,"BCryptCreateHash"));
        updateHash=reinterpret_cast<decltype(updateHash)>(GetProcAddress(cng,"BCryptHashData"));
        finishHash=reinterpret_cast<decltype(finishHash)>(GetProcAddress(cng,"BCryptFinishHash"));
        closeHash=reinterpret_cast<decltype(closeHash)>(GetProcAddress(cng,"BCryptDestroyHash"));
        if(!openAlg || !closeAlg || !beginHash || !updateHash || !finishHash || !closeHash ||
           openAlg(&sha,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)return false;
        // Keep read handles through the game lifetime, including late SDL
        // initialization. A read cannot race a writer replacing the same file.
        for(size_t i=0;i<(sizeof(names)/sizeof(names[0]));++i){
            wchar_t full[MAX_PATH]{};
            if(_snwprintf_s(full,MAX_PATH,_TRUNCATE,L"%s\\%s",directory,names[i])<0)return false;
            if(!files[i].open(full,false) || !matches(files[i].get(),imageTable+tagSize+i*32)){
                if(i<6)return false;
                // A missing provider disables additional languages and
                // add-ons. Never load or search for a replacement DLL.
                if(i==providerIndex){languagesOK=false;continue;}
                // Only the optional x64 renderer depends on this group.
                spatialOK=false;
            }
        }
        return true;
    }
};
}
