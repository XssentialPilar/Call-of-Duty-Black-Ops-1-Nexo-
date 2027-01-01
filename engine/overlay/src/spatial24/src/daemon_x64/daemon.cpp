#include <winsock2.h>
#include "../../../win32/bo1_loader_policy.h"
#include "../common/custom.h"
#include "../backends/objects.h"
#include "../backends/xa2.h"
#include "../backends/recorder.h"
#include "../backends/binaural.h"
#include "render.h"
#include "panel.h"
#include <filesystem>
#include <chrono>

static_assert(sizeof(void*)==8);
namespace spatial24 {
struct IAudioOutputBackend {
    virtual ~IAudioOutputBackend()=default;
    virtual bool push(const float*,unsigned) noexcept=0;
    virtual unsigned latencyFrames() const noexcept=0;
    virtual unsigned drops() const noexcept=0;
};
template<class Output> struct Stream final:IAudioOutputBackend {
    Output dev;
    bool push(const float *p,unsigned n)noexcept override{return dev.push(p,n);}
    unsigned latencyFrames()const noexcept override{return dev.latencyFrames();}
    unsigned drops()const noexcept override{return dev.droppedFrames();}
};
struct Disk final:IAudioOutputBackend {
    Recorder file;
    std::wstring directory;
    std::uint64_t budget{},accepted{};
    bool storageStop{};
    // Control thread only. Check the recording's actual directory, including
    // mounted volumes and the caller's quota. Leave room for RF64 metadata
    // and already accepted frames still in the asynchronous writer's queue.
    bool refresh(unsigned channels) noexcept {
        constexpr std::uint64_t reserve=(1ull<<30)+65536;
        ULARGE_INTEGER available{};
        if(!GetDiskFreeSpaceExW(directory.c_str(),&available,nullptr,nullptr) ||
           available.QuadPart<=reserve)return false;
        const auto freeFrames=(available.QuadPart-reserve)/(channels*sizeof(float));
        const auto pending=(std::min)(accepted,std::uint64_t{65536});
        if(freeFrames<pending+1024)return false;
        budget=freeFrames-pending;
        return true;
    }
    bool push(const float *p,unsigned n)noexcept override{
        if(n>budget || !file.push(p,n))return false;
        budget-=n;accepted+=n;
        return true;
    }
    unsigned latencyFrames()const noexcept override{return 0;}
    unsigned drops()const noexcept override{return 0;}
};
struct Session {
    Settings cfg;
    Layout d{};
    Render render;
    Panel panel;
    std::unique_ptr<Binaural> hrtf;
    std::unique_ptr<IAudioOutputBackend> output;
    Objects *objects{};
    Disk *record{};
    unsigned width{},extra{},lost{},fill{},failures{},nativeFrames{},fallbackFrames{},packets{};
    alignas(64) float pcm[MaxPins*Quantum]{},ears[2*Quantum]{},queue[MaxPins*512]{};
    bool prepare(const std::wstring& path){
        if(!cfg.read(path)||!cfg.bridge)return false;
        unsigned pins[MaxPins]{};
        const auto &name=cfg.backend;
        const bool adm=name==L"ADM_OSC_ObjectStream";
        const bool binaural=name==L"Binaural_SOFA_Virtualizer";
        if(cfg.layoutName==L"2.0_Binaural_HRTF"){
            if(!binaural)return false;
            cfg.layoutName=L"22.2_ITU_SystemH";
        }
        if(cfg.layoutName==L"auto"&&name==L"Windows_SpatialAudio_Objects")cfg.layoutName=L"7.1";
        if(!loadLayout(cfg,d,pins))return false;
        width=d.count;
        if(adm || name==L"Windows_SpatialAudio_Objects"){
            if(!cfg.remap.empty() || d.order)return false;
            auto sink=std::make_unique<Stream<Objects>>();
            objects=&sink->dev;output=std::move(sink);
            if(!objects->start(adm,cfg.device.c_str(),cfg.osc.c_str(),width))return false;
            width=objects->channels();
            if(width<8||width>MaxPins)return false;
            preset("7.1",d);
            for(unsigned i=8;i<width;++i)std::snprintf(d.speakers[i].label,24,"OBJ%u",i-7);
            d.count=width;
        }else{
            if(!render.prepare(d,cfg,pins))return false;
            if(name==L"RF64_Multichannel_Recorder" || name==L"Multichannel_Recorder"){
                if(const auto at=cfg.record.find(L"{id}");at!=std::wstring::npos)
                    cfg.record.replace(at,4,std::to_wstring(GetCurrentProcessId()));
                const std::filesystem::path p(cfg.record);
                if(!p.is_absolute() || p.extension()!=L".wav" || cfg.record.rfind(L"\\\\",0)==0)return false;
                auto sink=std::make_unique<Disk>();
                sink->directory=p.parent_path().wstring();
                if(!sink->refresh(width))return false;
                if(!sink->file.start(cfg.record.c_str(),width,Rate))return false;
                record=sink.get();output=std::move(sink);
            }else if(binaural || name==L"XAudio2_Native"){
                if(binaural){
                    if(d.order || width>64 || cfg.sofa.empty())return false;
                    for(unsigned i=0;i<width;++i)if(pins[i]!=i)return false;
                    hrtf=std::make_unique<Binaural>();
                    if(!hrtf->prepare(d,Rate,cfg.sofa.c_str()))return false;
                    width=2;extra=Binaural::latencyFrames;
                    preset("2.0_Stereo",d);
                }
                auto sink=std::make_unique<Stream<Native>>();
                if(width>8 || !sink->dev.start(width))return false;
                output=std::move(sink);
            }else if(name==L"WASAPI_Exclusive"||name==L"ASIO_64bit"){
                auto sink=std::make_unique<Stream<Device>>();
                if(!sink->dev.start(name==L"ASIO_64bit",cfg.device.c_str(),width,Rate))return false;
                output=std::move(sink);
            }else return false;
            const auto before=d;
            if(!hrtf)for(unsigned j=0;j<width;++j)d.speakers[pins[j]]=before.speakers[j];
        }
        if(cfg.diagnostics&&!panel.start(d))return false;
        // RF64, HOA components and object streams are authored pre-master.
        render.listening=!record && !objects && !render.field.d.order;
        return true;
    }
    unsigned latency()const noexcept{return render.mix.latency+extra+fill+output->latencyFrames();}
    bool send(const float* p,unsigned n) noexcept{
        if(objects)return output->push(p,n);
        while(n){
            unsigned add=std::min(n,cfg.frames-fill);
            std::memcpy(queue+width*fill,p,width*add*sizeof(float));
            p+=width*add;fill+=add;n-=add;
            if(fill==cfg.frames){
                fill=0;
                if(!output->push(queue,cfg.frames))return false;
            }
        }
        return true;
    }
    bool process(const Packet& b,float cpu) noexcept{
        if(b.count>MaxVoices||!b.frames||b.frames>Quantum)return false;
        for(unsigned j=0;j<b.count;++j){
            const auto& m=b.voice[j];
            if(m.channels<1||m.channels>2||m.bus>LFE_DIRECT)return false;
            if(m.bus==WORLD_3D)(m.fallback?fallbackFrames:nativeFrames)++;
        }
        ++packets;
        const unsigned calibration=!objects && cfg.diagnostics?panel.calibration():0;
        if(objects)objects->render(b,pcm,width);
        else render.process(b,pcm,calibration);
        if(hrtf)hrtf->process(pcm,ears,b.frames);
        float *final=hrtf?ears:pcm;
        bool ok=send(final,b.frames);
        if(!ok)lost+=b.frames;
        if(cfg.diagnostics)
            panel.publish(b,final,b.frames,width,cpu,latency()/48.f,lost+output->drops());
        return ok;
    }
    ~Session(){
        panel.stop();
        if(record){
            if(fill && !record->push(queue,fill))lost+=fill;
            record->file.stop();
            if(cfg.diagnostics || cfg.get(L"write_stats")==L"1"){
                auto path=cfg.record+L".txt";
                FILE* file=nullptr;
                if(!_wfopen_s(&file,path.c_str(),L"wx")&&file){
                    std::fprintf(file,"packets=%u tracks=%u recorded_frames=%llu native_3d_updates=%u matrix_updates=%u dropped_frames=%u valid=%u\n",
                        packets,width,(unsigned long long)record->file.framesWritten(),nativeFrames,fallbackFrames,lost,unsigned(record->file.good()));
                    if(record->storageStop)std::fputs("stop=storage_reserve_or_query_failure\n",file);
                    std::fclose(file);
                }
            }
        }
    }
};
using Clock=std::chrono::steady_clock;
static unsigned long long timestamp(const wchar_t* file){
    WIN32_FILE_ATTRIBUTE_DATA attrs{};
    if(!GetFileAttributesExW(file,GetFileExInfoStandard,&attrs))return 0;
    return (static_cast<unsigned long long>(attrs.ftLastWriteTime.dwHighDateTime)<<32)|attrs.ftLastWriteTime.dwLowDateTime;
}
static int run(Ring& r,HANDLE parent,const wchar_t* file){
    if(r.abi!=Ring::version || r.bytes!=sizeof(Ring))return 3;
    float cpu=0;
    auto stamp=timestamp(file);
    auto reload=[&](std::unique_ptr<Session>& s){
        r.online.store(0,std::memory_order_release);
        s.reset();
        r.tail.store(r.head.load(std::memory_order_acquire),std::memory_order_release);
        auto next=std::make_unique<Session>();
        if(!next->prepare(file))return false;
        s=std::move(next);
        r.outputPins=s->width;
        r.online.store(1,std::memory_order_release);
        return true;
    };
    std::unique_ptr<Session> s;
    auto allowRecording=[&]{
        Settings cfg;
        return cfg.read(file) && (cfg.backend==L"RF64_Multichannel_Recorder" || cfg.backend==L"Multichannel_Recorder");
    };
    bool recording=allowRecording();
    unsigned attempts=0;
    // Yield in the coordinator only. The XAPO producer never sleeps or signals a kernel event.
    const auto wait=CreateWaitableTimerExW(nullptr,nullptr,CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,TIMER_ALL_ACCESS);
    auto check=Clock::now();
    while(!r.close.load(std::memory_order_acquire)){
        const auto t=Clock::now();
        const bool refreshStorage=t>=check;
        if(t>=check){
            if(WaitForSingleObject(parent,0)!=WAIT_TIMEOUT)break;
            auto latest=timestamp(file);
            if(stamp!=latest){
                stamp=latest;
                r.online.store(0,std::memory_order_release);
                s.reset();recording=allowRecording();attempts=0;
            }
            check=t+std::chrono::milliseconds(750);
        }
        // The launcher parks one module while the other is active. Never
        // leave the standby engine holding the ASIO or exclusive endpoint.
        if(!recording && r.suspended.load(std::memory_order_acquire)){
            r.online.store(0,std::memory_order_release);
            s.reset();attempts=0;Sleep(15);continue;
        }
        if(!s){
            if(attempts>=3){Sleep(40);continue;}
            if(!reload(s)){++attempts;Sleep(200);continue;}
            attempts=0;
        }
        // Only the daemon coordinator polls the volume. Budget accounting
        // protects the reserve even when draining queued packets in bursts.
        // Session destruction drains the RF64 writer and patches its header.
        if(s->record && (s->record->budget<1024 ||
                         (refreshStorage && !s->record->refresh(s->width)))){
            r.online.store(0,std::memory_order_release);
            r.outputPins=0;
            s->record->storageStop=true;
            s.reset();attempts=3;continue;
        }
        const Packet* p=r.read();
        if(!p){
            for(int i=0;i<96;++i)_mm_pause();
            if(!r.read()){
                LARGE_INTEGER delay{};delay.QuadPart=-3500;
                if(wait&&SetWaitableTimer(wait,&delay,0,nullptr,nullptr,FALSE))
                    WaitForSingleObject(wait,2);
                else SwitchToThread();
            }
            continue;
        }
        const auto frames=p->frames;
        bool ok=s->process(*p,cpu);
        r.release();
        if(ok){
            r.latency=s->latency();s->failures=0;
            r.heartbeat.fetch_add(1,std::memory_order_release);
            r.online.store(s->record?1:2,std::memory_order_release);
        }else{
            r.online.store(1,std::memory_order_release);
            r.underruns.fetch_add(1);
            if(++s->failures>=8){r.online.store(0);s.reset();attempts=3;}
        }
        if(frames)cpu=.97f*cpu+.03f*(std::chrono::duration<float>(Clock::now()-t).count()*4800000.f/frames);
    }
    if(wait)CloseHandle(wait);
    r.online=0;
    return 0;
}
}
// The producer is a 32-bit process. Accept only two distinct, inherited
// handles and clear their inheritance before starting any renderer backend.
static HANDLE inheritedHandle(const wchar_t* value){
    if(!value || !*value)return nullptr;
    unsigned long long id=0;
    for(auto p=value;*p;++p){
        if(*p<L'0'||*p>L'9')return nullptr;
        id=id*10+unsigned(*p-L'0');
        if(id>=0x80000000ull)return nullptr;
    }
    HANDLE h=ULongToHandle(static_cast<ULONG>(id));
    DWORD flags{};
    return h && GetHandleInformation(h,&flags) && (flags&HANDLE_FLAG_INHERIT) &&
        SetHandleInformation(h,HANDLE_FLAG_INHERIT,0)?h:nullptr;
}
int wmain(int argc,wchar_t** argv){
    using namespace spatial24;
    if(argc!=5||wcscmp(argv[1],L"--stream")||!*argv[4]||!NexoImages::harden())return 1;
    HANDLE h=inheritedHandle(argv[2]),parent=inheritedHandle(argv[3]);
    if(!h||!parent||WaitForSingleObject(parent,0)!=WAIT_TIMEOUT){
        if(h)CloseHandle(h);
        if(parent)CloseHandle(parent);
        return 2;
    }
    auto* map=static_cast<Ring*>(MapViewOfFile(h,FILE_MAP_WRITE,0,0,sizeof(Ring)));
    CloseHandle(h);
    int code=3;
    if(map){
        if(map->abi==Ring::version && map->bytes==sizeof(Ring)){
            try{code=run(*map,parent,argv[4]);}catch(...){code=5;}
            map->online=0;
        }
        UnmapViewOfFile(map);
    }
    CloseHandle(parent);
    return code;
}
