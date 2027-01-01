#pragma once
#include "transport.h"
#include "../dsp/bass_management.h"
namespace spatial24 {
// Each index belongs to one BO1 source XAPO, not the lifetime of a game
// entity. Destruction of an XAudio2 voice drains its outstanding callbacks.
struct Control {Meta m{};float mix[2][16]{};bool dialogue{};};
struct Engine {
    static constexpr unsigned capacity=148;
    Latest<Control> params[capacity];
    Captured voice[capacity];
    struct Track {Smooth ramps[2][16];unsigned id;bool dialogue;};
    Track state[capacity]{};
    unsigned rate[capacity]{},format[capacity]{};
    std::atomic<bool> muted{};
    std::atomic<unsigned> percent{100};
    HMODULE lib{};
    Bridge *client{};
    using Open=Bridge* (__cdecl *)(const wchar_t*,const wchar_t*,unsigned,unsigned);
    int (__cdecl *send)(Bridge*,const Captured*,unsigned,unsigned,float){};
    void (__cdecl *shutdown)(Bridge*){};
    Field field;
    Bass bass;
    unsigned pins[MaxPins]{},channels{};
    float blend=1.f;
    bool local{},enabled{};
    bool configure(const Layout& automatic,bool silent) {
        muted=silent;percent=100;blend=1.f;
        wchar_t exe[2048]{};
        unsigned size=GetModuleFileNameW(nullptr,exe,2048);
        if(!size || size>=2048)return false;
        const std::wstring root=std::wstring(exe).substr(0,std::wstring(exe).find_last_of(L"\\/"))+L"\\NexoBO1";
        Settings cfg;
        if(!cfg.read(root+L"\\config\\bo1_spatial_master.ini"))return false;
        channels=automatic.count;
        if(cfg.bridge){
            wchar_t status[2]{};
            if(GetEnvironmentVariableW(L"NEXO_VERIFIED_AUDIO",status,2)!=1 || status[0]!=L'1')return false;
            lib=LoadLibraryExW((root+L"\\bo1_audio_hook_x86.dll").c_str(),nullptr,
                              LOAD_LIBRARY_SEARCH_SYSTEM32);
            if(!lib)return false;
            auto start=reinterpret_cast<Open>(GetProcAddress(lib,"openStream"));
            send=reinterpret_cast<decltype(send)>(GetProcAddress(lib,"sendStream"));
            shutdown=reinterpret_cast<decltype(shutdown)>(GetProcAddress(lib,"closeStream"));
            if(!start||!send||!shutdown || !(client=start(root.c_str(),cfg.ini.c_str(),Ring::version,sizeof(Captured)))){
                stop();return false;
            }
            client->ring->suspended.store(unsigned(silent),std::memory_order_release);
            enabled=true;return true;
        }
        if(cfg.backend!=L"XAudio2_Native" || cfg.algo==Algo::WFS || channels>16 || cfg.order>4)return false;
        Layout d{};
        if(cfg.layoutName==L"auto"){
            if(channels<=2)return true; // retain native stereo mix
            d=automatic;
        }else if(!cfg.loadPreset(d) || cfg.layoutName.rfind(L"2.0_",0)==0 && cfg.layoutName!=L"2.0_Stereo")return false;
        if(!cfg.finalize(d,pins)||d.order||d.count!=channels||!field.init(d,cfg))return false;
        bass.prepare(field,cfg);
        local=enabled=true;return true;
    }
    void stop() {
        enabled=local=false;
        if(client){shutdown(client);client=nullptr;}
        if(lib){FreeLibrary(lib);lib=nullptr;}
        for(unsigned i=0;i<capacity;++i){voice[i].ready=false;state[i]={};params[i].send({});}
    }
    void begin(unsigned idx,unsigned hz,unsigned fmt) noexcept {
        if(idx>=capacity)return;
        params[idx].send({});rate[idx]=hz;format[idx]=fmt;
    }
    void update(unsigned idx,Meta& m,bool direct) noexcept {
        if(idx>=capacity || !enabled || !m.channels || m.channels>2 || m.bus>LFE_DIRECT)return;
        m.format=format[idx];m.sourceHz=rate[idx];
        Control c{};c.m=m;c.dialogue=direct;
        if(local)for(unsigned a=0;a<m.channels;++a){
            float gains[MaxPins]{};
            field.map(m,a,gains);
            std::copy_n(gains,channels,c.mix[a]);
        }
        params[idx].send(c);
    }
    void source(unsigned i,unsigned in,unsigned n,const float* planar) noexcept {
        if(!enabled||i>=capacity||n>480||!n||!in||in>2)return;
        const Control& c=params[i].get();
        if(c.m.channels!=in)return;
        auto& v=voice[i];
        v.m=c.m;v.direct=c.dialogue;
        const bool fresh=state[i].id!=v.m.id;
        if(fresh)state[i]={};
        state[i].id=v.m.id;state[i].dialogue=c.dialogue;
        for(unsigned a=0;a<in;++a){
            std::memcpy(v.planes[a],planar+n*a,n*sizeof(float));
            if(local)for(unsigned j=0;j<channels;++j){
                auto& r=state[i].ramps[a][j];
                if(fresh)r.now=r.target=c.mix[a][j];
                r.aim(c.mix[a][j]);
            }
        }
        v.ready=true;
    }
    void sum(bool direct,unsigned count,unsigned frames,float* data) noexcept {
        if(!local||count!=channels||frames>480)return;
        for(unsigned i=0;i<capacity;++i){
            auto& v=voice[i];
            if(!v.ready || state[i].dialogue!=direct)continue;
            for(unsigned k=0;k<v.m.channels;++k)
                for(unsigned j=0;j<channels;++j)
                    state[i].ramps[k][j].add(v.planes[k],data+j*frames,frames);
            v.ready=false;
        }
    }
    void finish(unsigned count,unsigned n,float *data) noexcept {
        if(!enabled || count!=channels || n>480)return;
        if(client){
            const bool silent=muted.load(std::memory_order_relaxed);
            client->ring->suspended.store(unsigned(silent),std::memory_order_release);
            float gain=silent?0.f:.01f*percent.load(std::memory_order_relaxed);
            const bool remote=send(client,voice,capacity,n,gain)!=0;
            for(auto &v:voice)v.ready=false;
            for(unsigned i=0;i<n;++i){
                blend=std::clamp(blend+(remote?-1.f:1.f)/288.f,0.f,1.f);
                for(unsigned j=0;j<count;++j)data[j*n+i]*=blend;
            }
        }else if(local){
            float row[16];
            for(unsigned i=0;i<n;++i){
                for(unsigned j=0;j<count;++j)row[j]=data[j*n+i];
                bass.tick(row);
                for(unsigned j=0;j<count;++j)data[pins[j]*n+i]=row[j];
            }
        }
    }
};
inline Engine engine;
}
