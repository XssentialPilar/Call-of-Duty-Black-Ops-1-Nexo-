#pragma once
#include <windows.h>
// Boot-time inventory of cores available to this 32-bit process. No hard
// affinity changes. Unknown topology leaves placement to the OS.
struct BO1Processors {
    DWORD_PTR allowed=0, seen=0;
    unsigned logical=0, physical=0;
    struct Core { DWORD id; BYTE efficiency; } cores[sizeof(DWORD_PTR)*8]{};
    void add(DWORD_PTR mask, BYTE efficiency) {
        mask &= allowed & ~seen;
        if(!mask || physical>=sizeof(cores)/sizeof(cores[0])) return;
        seen|=mask;
        DWORD n=0;
        while(!(mask&1)){ ++n; mask>>=1; }
        unsigned pos=physical++;
        while(pos && cores[pos-1].efficiency<efficiency) {
            cores[pos]=cores[pos-1]; --pos;
        }
        cores[pos]={n,efficiency};
    }
    // Windows 10 CPU set records are variable in length. Read only the
    // documented common prefix, including on older SDKs and under WOW64.
    struct SetInfo {
        DWORD size,type,id;
        WORD group;
        BYTE index,core,cache,node,efficiency,flags;
    };
    static_assert(sizeof(SetInfo)==20);
    bool sets=false, hybrid=false, automatic=false;
    bool readSets(const unsigned char *bytes,DWORD size,const ULONG *ids,ULONG count) {
        constexpr unsigned bits=sizeof(DWORD_PTR)*8;
        DWORD_PTR coreMasks[256]{};
        BYTE classes[256]{};
        DWORD_PTR present=0, usable=0;
        for(DWORD offset=0;offset<size;){
            SetInfo row{};
            if(size-offset<sizeof row)return false;
            memcpy(&row,bytes+offset,sizeof row);
            if(row.size<sizeof row || row.size>size-offset)return false;
            offset+=row.size;
            if(row.type!=0)continue;
            if(row.group || row.index>=bits){ automatic=true; return false; }
            const DWORD_PTR bit=DWORD_PTR(1)<<row.index;
            if((present&bit)!=0)return false;
            present|=bit;
            if(!(allowed&bit))continue;
            bool selected=count==0;
            for(ULONG j=0;j<count && !selected;++j)selected=ids[j]==row.id;
            // Do not target a CPU reserved for another process. Parked
            // cores still count, but never force Windows to unpark one.
            if(!selected || (row.flags&6)==2)continue;
            usable|=bit;
            coreMasks[row.core]|=bit;
            classes[row.core]=row.efficiency;
            if(row.flags&1)automatic=true;
        }
        if(!usable || (allowed&present)!=allowed)return false;
        allowed=usable;
        logical=0;
        for(auto m=usable;m;m&=m-1)++logical;
        for(unsigned i=0;i<256;++i)if(coreMasks[i])add(coreMasks[i],classes[i]);
        sets=true;
        hybrid=physical>1 && cores[0].efficiency!=cores[physical-1].efficiency;
        return true;
    }
    void detect() {
        DWORD_PTR system=0;
        if(!GetProcessAffinityMask(GetCurrentProcess(),&allowed,&system)||!allowed) return;
        for(auto m=allowed;m;m&=m-1)++logical;
        auto k=GetModuleHandleW(L"kernel32.dll");
        using Ex=BOOL(WINAPI*)(LOGICAL_PROCESSOR_RELATIONSHIP,PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX,PDWORD);
        auto probe=reinterpret_cast<Ex>(GetProcAddress(k,"GetLogicalProcessorInformationEx"));
        alignas(8) unsigned char buffer[16384]{};
        DWORD size=sizeof(buffer);
        using Sets=BOOL(WINAPI*)(void*,ULONG,PULONG,HANDLE,ULONG);
        using Defaults=BOOL(WINAPI*)(HANDLE,PULONG,ULONG,PULONG);
        auto list=reinterpret_cast<Sets>(GetProcAddress(k,"GetSystemCpuSetInformation"));
        auto defaults=reinterpret_cast<Defaults>(GetProcAddress(k,"GetProcessDefaultCpuSets"));
        if(list && defaults){
            ULONG ids[256]{},count=0,used=0;
            if(defaults(GetCurrentProcess(),ids,256,&count) && count<=256 &&
               list(buffer,sizeof buffer,&used,GetCurrentProcess(),0) && used<=sizeof buffer &&
               readSets(buffer,used,ids,count))return;
            automatic=true;
        }
        if(probe && probe(RelationProcessorCore,reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buffer),&size)){
            for(DWORD offset=0;offset<size;){
                const auto rec=reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buffer+offset);
                if(!rec->Size || rec->Size>size-offset)break;
                // Group-relative processor numbers can alias under WOW64.
                if(rec->Processor.GroupCount!=1 || rec->Processor.GroupMask[0].Group!=0){
                    physical=0; seen=0; return;
                }
                add(rec->Processor.GroupMask[0].Mask,rec->Processor.EfficiencyClass);
                offset+=rec->Size;
            }
        } else {
            using Legacy=BOOL(WINAPI*)(PSYSTEM_LOGICAL_PROCESSOR_INFORMATION,PDWORD);
            auto fallback=reinterpret_cast<Legacy>(GetProcAddress(k,"GetLogicalProcessorInformation"));
            auto info=reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION>(buffer);
            size=sizeof(buffer);
            if(fallback && fallback(info,&size))
                for(unsigned i=0;i<size/sizeof(*info);++i)
                    if(info[i].Relationship==RelationProcessorCore) add(info[i].ProcessorMask,0);
        }
        if(seen!=allowed)physical=0;
        hybrid=physical>1 && cores[0].efficiency!=cores[physical-1].efficiency;
    }
    static const BO1Processors& get(){
        static const BO1Processors data=[] { BO1Processors result; result.detect(); return result; }();
        return data;
    }
    void hint(HANDLE thread,unsigned role) const {
        // On uniform cores the OS already tracks load, SMT and boost.
        // Prefer distinct fast cores for the two latency-sensitive jobs
        // only on a verified hybrid system. Leave workers unconstrained.
        if(thread && !automatic && hybrid && role<2 && role<physical &&
           cores[role].efficiency==cores[0].efficiency)
            SetThreadIdealProcessor(thread,cores[role].id);
    }
};