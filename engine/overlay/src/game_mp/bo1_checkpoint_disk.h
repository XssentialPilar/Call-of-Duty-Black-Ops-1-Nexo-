#pragma once
// Local SP only. Save indexes belong to the archive, never to a process.
#include "checkpoint_fields.h"
#include "checkpoint_record_set.h"
#include "checkpoint_resource_catalog.h"
#include <Windows.h>
#include <wincrypt.h>
#include <cmath>
#include <utility>
#pragma comment(lib, "crypt32.lib")

#include "bo1_campaign_continue.h"

namespace checkpoint::disk {
using campaign::levels;
using campaign::levelCount;
inline int MapIndex(const char* map) {
    if (map) for (unsigned i=0; i<levelCount; ++i)
        if (!_stricmp(map, levels[i])) return int(i);
    return -1;
}

struct Slot {
    int map = -1, progress = -1, skill = -1;
    float origin[3]{};
    Identity identity{};
    int saveId = 0; // NXS1 lacked the ID held by a suspended commitSave script.
    bool valid() const {
        return unsigned(saveId)<=0x3fffffffu && unsigned(map)<levelCount && unsigned(progress)<=50 && unsigned(skill)<4
            && identity.schema==2 && std::isfinite(origin[0]) && std::isfinite(origin[1]) && std::isfinite(origin[2]);
    }
};
struct Saved {
    Slot slot;
    bool fromBackup=false;
    std::vector<std::uint8_t> image;
    Resources refs;
};
struct Paths {
    std::string current, previous, pending;
    explicit Paths(const char* home) {
        if (!home || !*home) return;
        current=std::string(home)+"\\players\\campaign.nxs";
        previous=current+".bak";
        pending=current+"."+std::to_string(GetCurrentProcessId())+".pending";
    }
};
struct LocalData {
    DATA_BLOB blob{};
    ~LocalData(){ if(blob.pbData) LocalFree(blob.pbData); }
};
struct LocalFile {
    HANDLE handle;
    ~LocalFile(){ if(handle!=INVALID_HANDLE_VALUE) CloseHandle(handle); }
};

// DPAPI (per Windows user) authenticates the complete envelope before any VM,
// animation, collision or native records can reach the engine's deserializers.
constexpr DWORD maxFile = DWORD(kMaxBytes) + 65536;
inline bool Stage(const Paths& paths,const Slot& slot,const std::vector<std::uint8_t>& image,
                  const Resources& resources) noexcept {
    try {
        if(paths.pending.empty() || !slot.valid() || image.empty() || image.size()>kMaxBytes
           || resources.scriptReferences.size()>128) return false;
        std::vector<std::uint8_t> bytes;
        bytes.reserve(image.size()+576);
        auto word=[&](std::uint32_t x) {
            for(unsigned i=0;i<4;++i) bytes.push_back(std::uint8_t(x>>(8*i)));
        };
        word(slot.saveId ? 0x3253584E : 0x3153584E); // NXS2 or legacy NXS1
        word(slot.map); word(slot.progress); word(slot.skill);
        word(slot.identity.map); word(slot.identity.script); word(slot.identity.schema);
        if(slot.saveId)word(unsigned(slot.saveId));
        for(float x:slot.origin){std::uint32_t u;std::memcpy(&u,&x,4);word(u);}
        word(static_cast<unsigned>(resources.scriptReferences.size()));
        for(const auto& ref:resources.scriptReferences) {
            if(!ref.archiveId || ref.archiveId>=0x7ffe) return false;
            word(ref.archiveId);
        }
        bytes.insert(bytes.end(),image.begin(),image.end());
        DATA_BLOB plain{DWORD(bytes.size()),bytes.data()};
        LocalData sealed;
        if(!CryptProtectData(&plain,L"NEXO BO1 SP",nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&sealed.blob)
           || sealed.blob.cbData>maxFile) return false;
        LocalFile file{CreateFileA(paths.pending.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,
                                   FILE_ATTRIBUTE_NORMAL,nullptr)};
        DWORD written=0;
        return file.handle!=INVALID_HANDLE_VALUE
            && WriteFile(file.handle,sealed.blob.pbData,sealed.blob.cbData,&written,nullptr)
            && written==sealed.blob.cbData && FlushFileBuffers(file.handle);
    }catch(...){return false;}
}
inline bool Promote(const Paths& paths, bool keepBackup=false) {
    if(paths.pending.empty() || GetFileAttributesA(paths.pending.c_str())==INVALID_FILE_ATTRIBUTES) return false;
    constexpr DWORD flags=MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH;
    if(!keepBackup && !MoveFileExA(paths.current.c_str(),paths.previous.c_str(),flags) && GetLastError()!=ERROR_FILE_NOT_FOUND)
        return false;
    // The previous committed image remains readable even after an interrupted rename.
    return MoveFileExA(paths.pending.c_str(),paths.current.c_str(),flags)!=FALSE;
}
inline bool Read(const std::string& path,int progress,Saved& result) noexcept {
    try {
        if(path.empty())return false;
        LocalFile file{CreateFileA(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,
                                   nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr)};
        LARGE_INTEGER n{};
        if(file.handle==INVALID_HANDLE_VALUE || !GetFileSizeEx(file.handle,&n) || n.QuadPart<44 || n.QuadPart>maxFile)
            return false;
        std::vector<std::uint8_t> bytes(n.LowPart);
        DWORD count=0;
        if(!ReadFile(file.handle,bytes.data(),n.LowPart,&count,nullptr)||count!=n.LowPart)return false;
        DATA_BLOB sealed{count,bytes.data()};
        LocalData open;
        if(!CryptUnprotectData(&sealed,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&open.blob)
           || open.blob.cbData<44 || open.blob.cbData>maxFile) return false;
        const auto* p=open.blob.pbData;
        const auto* end=p+open.blob.cbData;
        auto word=[&](){
            if(end-p<4)throw std::runtime_error("short campaign header");
            std::uint32_t value; std::memcpy(&value,p,4);p+=4;return value;
        };
        const auto version=word();
        if(version!=0x3153584E && version!=0x3253584E)return false;
        Saved candidate;
        auto& slot=candidate.slot;
        slot.map=int(word());slot.progress=int(word());slot.skill=int(word());
        slot.identity={word(),word(),word()};
        if(version==0x3253584E){
            slot.saveId=int(word());
            if(slot.saveId<=0)return false;
        }
        for(float& x:slot.origin){const auto u=word();std::memcpy(&x,&u,4);}
        if(!slot.valid() || !campaign::canResume(slot.map,slot.progress,progress))return false;
        const unsigned roots=word();
        if(roots>128)return false;
        for(unsigned i=0;i<roots;++i){
            const unsigned id=word();
            if(!id||id>=0x7ffe)return false;
            // Temporary staging handles only. ApplyServer uses saveIdMapRev after Scr_LoadVariables.
            candidate.refs.BindScript(static_cast<std::uint16_t>(i+1),static_cast<std::uint16_t>(id));
        }
        candidate.image.assign(p,end);
        Image decoded; std::string error;
        if(!Decode(candidate.image,slot.identity,decoded,error)||Mask(decoded)!=kAllSections)return false;
        for(const auto& section:decoded.sections)if(section.id==SectionId::World) {
            for(const auto& record:ParseNativeRecords(SectionId::World,section.bytes))if(record.group==8){
                std::vector<ResourceDescriptor> catalog; Resources metadata;
                FieldReader reader(record.bytes,metadata);
                ResourceCatalogFields(reader,catalog);reader.Finish();
                for(const auto& desc:catalog)candidate.refs.entries.push_back({desc.kind,nullptr});
            }
        }
        if(candidate.refs.entries.empty())return false;
        result=std::move(candidate);return true;
    }catch(...){return false;}
}
inline bool Select(const Paths& paths,int progress,Saved& result) {
    if(Read(paths.current,progress,result))return true;
    if(!Read(paths.previous,progress,result))return false;
    result.fromBackup=true;
    return true;
}
inline bool Retire(const Paths& paths) {
    for(const auto& path:{paths.previous,paths.current}) {
        if(path.empty()) return false;
        if(!MoveFileExA(path.c_str(),(path+".old").c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)
           && GetLastError()!=ERROR_FILE_NOT_FOUND)return false;
    }
    return true;
}
}
