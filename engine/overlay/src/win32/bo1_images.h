#pragma once
// This header is for the PC launcher only. No process enumeration, drivers,
// network reputation service or heuristics about software on a player's PC.
#include <bcrypt.h>
#include "bo1_private_images.h"

namespace NexoImages {
inline constexpr const wchar_t *names[]={
    L"BO1-Story.dll", L"BO1-Multiplayer.dll", L"steam_api.dll",
    L"msvcp140.dll", L"vcruntime140.dll", L"BO1-Pads\\SDL3.dll",
    L"bo1_audio_hook_x86.dll", L"bo1_spatial_daemon_x64.exe", L"libmysofa.dll"
};
constexpr size_t tagSize=sizeof("NEXO-LOCAL-IMAGES-01")-1;
static_assert(sizeof imageTable==tagSize + (sizeof(names)/sizeof(names[0]))*32);

inline bool harden() {
    // The original game supplies binkw32.dll in the application directory.
    // Do not search arbitrary working directories or PATH for later imports.
    auto kernel=GetModuleHandleW(L"kernel32.dll");
    auto policy=reinterpret_cast<decltype(&SetProcessMitigationPolicy)>(
        GetProcAddress(kernel,"SetProcessMitigationPolicy"));
    if(policy){
        PROCESS_MITIGATION_EXTENSION_POINT_DISABLE_POLICY extensions{};
        extensions.DisableExtensionPoints=1;
        policy(ProcessExtensionPointDisablePolicy,&extensions,sizeof extensions);
        PROCESS_MITIGATION_IMAGE_LOAD_POLICY images{};
        images.NoRemoteImages=1;
        images.NoLowMandatoryLabelImages=1;
        images.PreferSystem32Images=1;
        if(!policy(ProcessImageLoadPolicy,&images,sizeof images)){
            // Earlier Windows releases may lack PreferSystem32Images.
            images.PreferSystem32Images=0;
            policy(ProcessImageLoadPolicy,&images,sizeof images);
        }
    }
    auto restrictSearch=reinterpret_cast<decltype(&SetDefaultDllDirectories)>(
        GetProcAddress(kernel,"SetDefaultDllDirectories"));
    return restrictSearch && restrictSearch(LOAD_LIBRARY_SEARCH_APPLICATION_DIR|
        LOAD_LIBRARY_SEARCH_SYSTEM32|LOAD_LIBRARY_SEARCH_USER_DIRS);
}

class VerifiedFiles {
    HANDLE files[(sizeof(names)/sizeof(names[0]))]{};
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
    bool spatialOK=true;
    VerifiedFiles()=default;
    VerifiedFiles(const VerifiedFiles&)=delete;
    VerifiedFiles &operator=(const VerifiedFiles&)=delete;
    ~VerifiedFiles(){
        for(auto file:files)if(file && file!=INVALID_HANDLE_VALUE)CloseHandle(file);
        if(sha && closeAlg)closeAlg(sha,0);
        if(cng)FreeLibrary(cng);
    }
    bool open(const wchar_t *directory){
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
            files[i]=CreateFileW(full,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                FILE_ATTRIBUTE_NORMAL|FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
            if(files[i]==INVALID_HANDLE_VALUE || !matches(files[i],imageTable+tagSize+i*32)){
                if(i<6)return false;
                // Only the optional x64 renderer depends on this group.
                spatialOK=false;
            }
        }
        return true;
    }
};
}
