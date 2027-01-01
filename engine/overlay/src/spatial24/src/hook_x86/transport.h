#pragma once
#include "../common/shared_memory_ipc.hpp"
#include <windows.h>
#include <new>
#include <cstdio>
#include <string>
namespace spatial24 {
struct Captured {
    Meta m{};
    float planes[2][480]{};
    bool ready{},direct{};
};
// Only the renderer receives these two temporary, inheritable duplicates.
// The permanent engine mapping has no name or inheritable handle.
struct RendererStartup {
    HANDLE handles[2]{};
    LPPROC_THREAD_ATTRIBUTE_LIST list{};
    RendererStartup()=default;
    RendererStartup(const RendererStartup&)=delete;
    RendererStartup& operator=(const RendererStartup&)=delete;
    ~RendererStartup(){
        if(list){DeleteProcThreadAttributeList(list);HeapFree(GetProcessHeap(),0,list);}
        for(auto h:handles)if(h)CloseHandle(h);
    }
    bool prepare(HANDLE mapping){
        const auto self=GetCurrentProcess();
        if(!DuplicateHandle(self,mapping,self,&handles[0],FILE_MAP_READ|FILE_MAP_WRITE,TRUE,0) ||
           !DuplicateHandle(self,self,self,&handles[1],SYNCHRONIZE,TRUE,0))return false;
        SIZE_T bytes=0;
        InitializeProcThreadAttributeList(nullptr,1,0,&bytes);
        if(!bytes)return false;
        auto attrs=static_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(HeapAlloc(GetProcessHeap(),0,bytes));
        if(!attrs)return false;
        if(!InitializeProcThreadAttributeList(attrs,1,0,&bytes)){
            HeapFree(GetProcessHeap(),0,attrs);return false;
        }
        list=attrs;
        return UpdateProcThreadAttribute(list,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
            handles,sizeof handles,nullptr,nullptr)!=FALSE;
    }
};
struct Bridge {
    Latest<NativeProfile> profile;
    HANDLE mapping{},child{};
    Ring *ring{};
    unsigned lastAck{},late{},serial{};
    bool start(const std::wstring& folder,const std::wstring& ini){
        if(ring)return false;
        if(folder.empty()||ini.empty()||folder.find(L'"')!=std::wstring::npos ||
           ini.find(L'"')!=std::wstring::npos)return false;
        mapping=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(Ring),nullptr);
        if(!mapping)return false;
        RendererStartup renderer;
        if(!renderer.prepare(mapping)){stop();return false;}
        const std::wstring app=folder+L"\\bo1_spatial_daemon_x64.exe";
        std::wstring cmd=L"\""+app+L"\" --stream "+
            std::to_wstring(HandleToUlong(renderer.handles[0]))+L" "+
            std::to_wstring(HandleToUlong(renderer.handles[1]))+L" \""+ini+L"\"";
        auto p=MapViewOfFile(mapping,FILE_MAP_WRITE,0,0,sizeof(Ring));
        if(!p){stop();return false;}
        ring=new(p) Ring;
        ring->init();serial=late=lastAck=0;
        STARTUPINFOEXW si{};
        si.StartupInfo.cb=sizeof si;
        si.lpAttributeList=renderer.list;
        PROCESS_INFORMATION proc{};
        if(!CreateProcessW(app.c_str(),cmd.data(),nullptr,nullptr,TRUE,
                           CREATE_NO_WINDOW|EXTENDED_STARTUPINFO_PRESENT,nullptr,folder.c_str(),&si.StartupInfo,&proc)){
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
        if(!ring || !voices || !frames || frames>480 || count>MaxVoices ||
           !std::isfinite(gain) || gain<0.f || gain>2.5f)return false; // BO1 allows 250% per output.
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
                if(!v.m.channels || v.m.channels>2 || v.m.bus>LFE_DIRECT)continue;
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
