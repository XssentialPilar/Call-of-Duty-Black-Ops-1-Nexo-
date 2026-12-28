#pragma once
#include "../common/shared_memory_ipc.hpp"
#include <windows.h>
#include <objbase.h>
#include <new>
#include <cstdio>
#include <string>
namespace spatial24 {
struct Captured {
    Meta m{};
    float planes[2][480]{};
    bool ready{},direct{};
};
struct Bridge {
    Latest<NativeProfile> profile;
    HANDLE mapping{},child{};
    Ring *ring{};
    unsigned lastAck{},late{},serial{};
    bool start(const std::wstring& folder,const std::wstring& ini){
        if(ring)return false;
        GUID id{};
        if(FAILED(CoCreateGuid(&id)))return false;
        wchar_t guid[50]{};
        StringFromGUID2(id,guid,50);
        std::wstring key=L"Local\\NEXO-S24-"+std::wstring(guid);
        std::wstring app=folder+L"\\bo1_spatial_daemon_x64.exe";
        std::wstring cmd=L"\""+app+L"\" --attach \""+key+L"\" \""+ini+L"\" "+std::to_wstring(GetCurrentProcessId());
        mapping=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(Ring),key.c_str());
        if(!mapping || GetLastError()==ERROR_ALREADY_EXISTS){stop();return false;}
        auto p=MapViewOfFile(mapping,FILE_MAP_ALL_ACCESS,0,0,sizeof(Ring));
        if(!p){stop();return false;}
        ring=new(p) Ring;
        ring->init();serial=late=lastAck=0;
        STARTUPINFOW si{};si.cb=sizeof si;PROCESS_INFORMATION proc{};
        if(!CreateProcessW(app.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,folder.c_str(),&si,&proc)){
            stop();return false;
        }
        CloseHandle(proc.hThread);child=proc.hProcess;
        return true;
    }
    void stop(){
        if(ring){ring->close.store(1,std::memory_order_release);UnmapViewOfFile(ring);ring=nullptr;}
        if(mapping){CloseHandle(mapping);mapping=nullptr;}
        if(child){CloseHandle(child);child=nullptr;}
    }
    // Called once by the final submix after all source effects have completed.
    // Return true only for a live, audible renderer. Recording is a parallel tap.
    bool submit(const Captured *voices,unsigned count,unsigned frames,float gain) noexcept {
        if(!ring || !frames || frames>480 || count>MaxVoices)return false;
        auto& r=*ring;
        const unsigned state=r.online.load(std::memory_order_acquire);
        if(!state || r.close.load(std::memory_order_relaxed))return false;
        unsigned ack=r.heartbeat.load(std::memory_order_acquire);
        if(lastAck==ack){if(late<6)++late;}else{lastAck=ack;late=0;}
        const unsigned pieces=(frames+Quantum-1)/Quantum;
        if(r.head.load(std::memory_order_relaxed)-r.tail.load(std::memory_order_acquire)>Slots-pieces){
            r.overruns.fetch_add(1,std::memory_order_relaxed);return false;
        }
        const auto &mix=profile.get();
        for(unsigned first=0;first<frames;first+=Quantum){
            auto *b=r.write();if(!b)return false;
            b->profile=mix;
            b->count=0;b->serial=serial++;b->frames=(std::min)(frames-first,Quantum);
            for(unsigned i=0;i<count;++i){
                if(!voices[i].ready)continue;
                const auto& v=voices[i];
                const auto k=b->count++;
                b->voice[k]=v.m;
                b->direct[k]=v.direct;
                for(unsigned j=0;j<v.m.channels;++j){
                    const float *src=v.planes[j]+first;
                    auto *dst=b->pcm[k][j];
                    for(unsigned f=0;f<b->frames;++f)dst[f]=src[f]*gain;
                }
            }
            r.publish();
        }
        return state==2 && late<4 && ack!=0;
    }
};
}
