#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <audioclient.h>
#include <mmdeviceapi.h>
#include <process.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <new>

namespace spatial24 {
namespace output_detail {

static_assert(std::atomic<unsigned>::is_always_lock_free && std::atomic<void*>::is_always_lock_free);
constexpr unsigned capacity=8192, maxPeriod=4096, maxOutputs=128, maxPush=512;

// Single interleaved producer on XAudio2, single consumer on the device clock.
// Head and tail are unsigned frame counters; subtraction survives wraparound.
struct Queue {
    unsigned channels{};
    std::atomic<unsigned> head{},tail{},lost{};
    float pcm[capacity*maxOutputs]{};
    std::atomic<bool> failed{};
    unsigned overflows{},starved{},target{};
    bool primed{};
    double average{},fraction{},correction{};
    float previous[maxOutputs]{};

    unsigned depth()const noexcept {
        const unsigned w=head.load(std::memory_order_acquire);
        const unsigned r=tail.load(std::memory_order_acquire);
        return w-r<=capacity?w-r:0u;
    }
    bool put(const float *src,unsigned n)noexcept{
        return put(src,n,[](unsigned){});
    }
    template<class Stamp>
    bool put(const float *src,unsigned n,Stamp stamp)noexcept{
        if(!src || !n || n>maxPush || failed.load(std::memory_order_relaxed))return false;
        const unsigned w=head.load(std::memory_order_relaxed);
        if(w-tail.load(std::memory_order_acquire)>capacity-n){
            lost.fetch_add(n,std::memory_order_relaxed);
            if(++overflows>=8)failed=true;
            return false;
        }
        overflows=0;
        const unsigned offset=w%capacity;
        const unsigned first=(std::min)(n,capacity-offset);
        std::memcpy(pcm+offset*channels,src,first*channels*sizeof(float));
        if(first<n)std::memcpy(pcm,src+first*channels,(n-first)*channels*sizeof(float));
        stamp(w);
        head.store(w+n,std::memory_order_release);
        return true;
    }
    const float *at(unsigned frame)const noexcept{return pcm+(frame%capacity)*channels;}
    static float finite(float v)noexcept{
        return std::isfinite(v)?(std::clamp)(v,-1.f,1.f):0.f;
    }
    template<class Write>
    bool render(unsigned n,Write write)noexcept{
        if(!n || n>maxPeriod || failed.load())return false;
        unsigned r=tail.load(std::memory_order_relaxed);
        const unsigned available=head.load(std::memory_order_acquire)-r;
        if(!primed){
            if(available<n+480)return false;
            target=available;
            primed=true;average=0;fraction=0;correction=0;
            std::memcpy(previous,at(r),channels*sizeof(float));
        }
        // Bound backlog after a lost driver event, instead of replaying stale audio.
        if(available>n+4*maxPush){
            lost.fetch_add(available,std::memory_order_relaxed);
            tail.store(r+available,std::memory_order_release);
            primed=false;
            if(++starved>=6)failed=true;
            return false;
        }
        // Smooth the sawtooth from the independent 10 ms game clock. Matching
        // clocks take the direct path. Limit pitch trim to +/-500 ppm.
        average+=(double(available)-double(target)-average)*double(n)/24000.;
        const double error=average-(std::clamp)(average,-240.,240.);
        correction+=( (std::clamp)(error/200000.,-.0005,.0005)-correction)*double(n)/9600.;
        if(!error && std::abs(correction)<1.e-8)correction=0;
        const double step=1.+correction;
        const bool resample=fraction!=0 || correction!=0;
        if(available<(resample?unsigned(fraction+step*(n-1))+3:n)){
            lost.fetch_add((std::max)(n,available),std::memory_order_relaxed);
            tail.store(r+available,std::memory_order_release);
            primed=false;
            if(++starved>=6)failed=true;
            return false;
        }
        starved=0;
        for(unsigned i=0;i<n;++i){
            const auto *b=at(r);
            const auto *c=at(r+1);
            const auto *d=at(r+2);
            const float t=float(fraction);
            for(unsigned k=0;k<channels;++k){
                float v=b[k];
                if(t){
                    const float x=previous[k],y=c[k],z=d[k];
                    v+=.5f*t*((y-x)+t*((2*x-5*v+4*y-z)+t*(3*(v-y)+z-x)));
                }
                write(i,k,finite(v),r);
            }
            fraction+=step;
            const unsigned advance=unsigned(fraction);
            if(advance){
                r+=advance;
                fraction-=advance;
                std::memcpy(previous,at(r-1),channels*sizeof(float));
            }
        }
        tail.store(r,std::memory_order_release);
        return true;
    }
};

// Integer packing on Windows is little-endian. ASIO's 24-in-32 is
// right-justified with sign extension; WAVEFORMATEXTENSIBLE is left-justified.
enum class Format { Invalid, Float, Double, I16, I24, I32, Low16, Low18, Low20, Low24, High24 };
inline Format asioFormat(long v)noexcept{
    switch(v){
        case 16:return Format::I16; case 17:return Format::I24;
        case 18:return Format::I32; case 19:return Format::Float;
        case 20:return Format::Double; case 24:return Format::Low16;
        case 25:return Format::Low18; case 26:return Format::Low20;
        case 27:return Format::Low24; default:return Format::Invalid;
    }
}
inline unsigned stride(Format f)noexcept{
    return f==Format::I16?2u:f==Format::I24?3u:f==Format::Double?8u:4u;
}
inline void encode(BYTE *p,Format f,float v)noexcept{
    if(f==Format::Float){std::memcpy(p,&v,4);return;}
    if(f==Format::Double){double x=v;std::memcpy(p,&x,8);return;}
    const int bits=f==Format::I32?32:f==Format::I16||f==Format::Low16?16:
                   f==Format::Low18?18:f==Format::Low20?20:24;
    const double scale=double(std::uint32_t(1)<<(bits-1));
    const double q=(std::clamp)(double(v)*scale,-scale,scale-1.);
    auto x=std::uint32_t(std::int32_t(q+(q<0?-.5:.5)));
    if(f==Format::High24)x<<=8;
    std::memcpy(p,&x,stride(f));
}

template<class T> struct Com {
    T *p{};
    void clear(){if(p)p->Release();p=nullptr;}
    ~Com(){clear();}
};
struct Event {
    HANDLE h{};
    ~Event(){if(h)CloseHandle(h);}
};

// ASIO host binary interface for a registered Windows driver. Only COM's
// IUnknown uses stdcall. The driver slots are C++ instance methods and the
// four host callbacks use cdecl. No external driver loader or SDK needed.
#pragma pack(push,4)
struct Pin {long input,index;void *bank[2];};
struct PinInfo {long index,input,active,group,type;char label[32];};
struct Callbacks {
    void (__cdecl *swap)(long,long);
    void (__cdecl *rate)(double);
    long (__cdecl *message)(long,long,void*,double*);
    void * (__cdecl *timed)(void*,long,long);
};
struct Driver: IUnknown {
    virtual long init(void*)=0;
    virtual void name(char*)=0;
    virtual long version()=0;
    virtual void error(char*)=0;
    virtual long start()=0;
    virtual long stop()=0;
    virtual long count(long*,long*)=0;
    virtual long latencies(long*,long*)=0;
    virtual long sizes(long*,long*,long*,long*)=0;
    virtual long supports(double)=0;
    virtual long rate(double*)=0;
    virtual long setRate(double)=0;
    virtual long clocks(void*,long*)=0;
    virtual long setClock(long)=0;
    virtual long position(void*,void*)=0;
    virtual long pin(PinInfo*)=0;
    virtual long create(Pin*,long,long,Callbacks*)=0;
    virtual long dispose()=0;
    virtual long panel()=0;
    virtual long future(long,void*)=0;
    virtual long ready()=0;
};
#pragma pack(pop)
static_assert(sizeof(Pin)==8+2*sizeof(void*) && sizeof(PinInfo)==52);

inline WAVEFORMATEXTENSIBLE wave(unsigned channels,Format kind,DWORD mask)noexcept{
    WAVEFORMATEXTENSIBLE w{};
    const unsigned bytes=stride(kind);
    w.Format={WAVE_FORMAT_EXTENSIBLE,WORD(channels),48000,48000*channels*bytes,
              WORD(channels*bytes),WORD(8*bytes),22};
    w.Samples.wValidBitsPerSample=kind==Format::High24?24:w.Format.wBitsPerSample;
    w.dwChannelMask=mask;
    w.SubFormat={kind==Format::Float?3u:1u,0,0x10,{0x80,0,0,0xaa,0,0x38,0x9b,0x71}};
    return w;
}
inline DWORD speakerMask(unsigned count)noexcept{
    switch(count){
        case 1:return 0x4;
        case 2:return 0x3;
        case 4:return 0x33;
        case 6:return 0x3f;
        case 8:return 0x63f;
        case 18:return 0x3ffff;
        default:return 0;
    }
}

struct Session {
    Queue audio;
    wchar_t endpoint[1024]{};
    Event quit,ready;
    std::atomic<unsigned> latency{},beats{};
    std::atomic<bool> online{};
    bool asio{};
    HWND window{};
    Driver *driver{};
    Pin pins[maxOutputs]{};
    Format formats[maxOutputs]{};
    unsigned period{};
    bool signalReady{};
    std::atomic_flag busy=ATOMIC_FLAG_INIT;
    inline static std::atomic<Session*> owner{};
    inline static std::atomic<unsigned> callbacks{};

    void started(){
        online.store(true,std::memory_order_release);
        SetEvent(ready.h);
    }
    bool stopping()const{
        return audio.failed.load() || WaitForSingleObject(quit.h,0)!=WAIT_TIMEOUT;
    }
    bool exclusive(IMMDevice *dev){
        Com<IAudioClient> client;
        auto activate=[&]{
            client.clear();
            return SUCCEEDED(dev->Activate(__uuidof(IAudioClient),CLSCTX_INPROC_SERVER,nullptr,
                                           reinterpret_cast<void**>(&client.p)));
        };
        if(!activate())return false;
        const unsigned channels=audio.channels;
        WAVEFORMATEXTENSIBLE format{};
        Format selected=Format::Invalid;
        DWORD mask=speakerMask(channels);
        WAVEFORMATEX *mix=nullptr;
        if(SUCCEEDED(client.p->GetMixFormat(&mix)) && mix){
            if(mix->nChannels==channels && mix->wFormatTag==WAVE_FORMAT_EXTENSIBLE && mix->cbSize>=22)
                mask=reinterpret_cast<WAVEFORMATEXTENSIBLE*>(mix)->dwChannelMask;
            CoTaskMemFree(mix);
        }
        for(DWORD m:{mask,DWORD(0)}){
            for(auto kind:{Format::Float,Format::I32,Format::High24,Format::I24}){
                format=wave(channels,kind,m);
                if(client.p->IsFormatSupported(AUDCLNT_SHAREMODE_EXCLUSIVE,&format.Format,nullptr)==S_OK){
                    selected=kind;break;
                }
            }
            if(selected!=Format::Invalid || !mask)break;
        }
        if(selected==Format::Invalid)return false;
        REFERENCE_TIME normal=0,minimum=0;
        if(FAILED(client.p->GetDevicePeriod(&normal,&minimum)))return false;
        REFERENCE_TIME length=(std::max)(minimum,REFERENCE_TIME(50000));
        auto init=[&]{
            return client.p->Initialize(AUDCLNT_SHAREMODE_EXCLUSIVE,AUDCLNT_STREAMFLAGS_EVENTCALLBACK|
                AUDCLNT_STREAMFLAGS_NOPERSIST,length,length,&format.Format,nullptr);
        };
        HRESULT hr=init();
        if(hr==AUDCLNT_E_BUFFER_SIZE_NOT_ALIGNED){
            UINT32 aligned=0;
            if(FAILED(client.p->GetBufferSize(&aligned)) || !aligned || aligned>maxPeriod || !activate())return false;
            length=(10000000LL*aligned+24000)/48000;
            hr=init();
        }
        if(FAILED(hr))return false;
        Event event{CreateEventW(nullptr,FALSE,FALSE,nullptr)};
        Com<IAudioRenderClient> writer;
        if(!event.h || FAILED(client.p->SetEventHandle(event.h)) ||
            FAILED(client.p->GetBufferSize(&period)) || !period || period>maxPeriod ||
            FAILED(client.p->GetService(__uuidof(IAudioRenderClient),reinterpret_cast<void**>(&writer.p))))return false;
        REFERENCE_TIME latencyTime=0;
        latency=SUCCEEDED(client.p->GetStreamLatency(&latencyTime)) && latencyTime>0 && latencyTime<10000000?
                unsigned((latencyTime*48000+9999999)/10000000):period;
        BYTE *dst=nullptr;
        if(FAILED(writer.p->GetBuffer(period,&dst)) ||
           FAILED(writer.p->ReleaseBuffer(period,AUDCLNT_BUFFERFLAGS_SILENT)) ||
           FAILED(client.p->Start()))return false;
        const unsigned bytes=stride(selected);
        const HANDLE events[]{quit.h,event.h};
        while(!audio.failed.load() && WaitForMultipleObjects(2,events,FALSE,1000)==WAIT_OBJECT_0+1){
            if(FAILED(writer.p->GetBuffer(period,&dst)) || !dst)break;
            const bool filled=audio.render(period,[&](unsigned i,unsigned ch,float x,unsigned){
                encode(dst+(i*channels+ch)*bytes,selected,x);
            });
            if(FAILED(writer.p->ReleaseBuffer(period,filled?0:AUDCLNT_BUFFERFLAGS_SILENT)))break;
            if(!online.load())started();
        }
        client.p->Stop();
        return true;
    }
    void wasapi(){
        Com<IMMDeviceEnumerator> api;
        Com<IMMDevice> dev;
        if(FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_INPROC_SERVER,
                                   __uuidof(IMMDeviceEnumerator),reinterpret_cast<void**>(&api.p))))return;
        HRESULT hr=*endpoint?api.p->GetDevice(endpoint,&dev.p):
                              api.p->GetDefaultAudioEndpoint(eRender,eConsole,&dev.p);
        if(SUCCEEDED(hr) && dev.p)exclusive(dev.p);
    }

    void writeBank(unsigned bank)noexcept{
        if(bank>1 || busy.test_and_set(std::memory_order_acquire)){audio.failed=true;return;}
        const bool filled=audio.render(period,[&](unsigned i,unsigned c,float x,unsigned){
            encode(static_cast<BYTE*>(pins[c].bank[bank])+i*stride(formats[c]),formats[c],x);
        });
        if(!filled){
            for(unsigned c=0;c<audio.channels;++c)
                std::memset(pins[c].bank[bank],0,period*stride(formats[c]));
        }
        if(signalReady)driver->ready();
        beats.fetch_add(1,std::memory_order_relaxed);
        busy.clear(std::memory_order_release);
    }
    // ASIO passes no user pointer. Pin a single active driver until its
    // callbacks complete, even during reset or device removal.
    struct Visit {
        Session *s;
        Visit()noexcept{++callbacks;s=owner.load();}
        ~Visit(){--callbacks;}
    };
    static void __cdecl swap(long bank,long){
        Visit v;if(v.s)v.s->writeBank(unsigned(bank));
    }
    static void *__cdecl timed(void *info,long bank,long direct){
        swap(bank,direct);
        return info;
    }
    static void __cdecl changed(double rate){
        Visit v;if(v.s && rate!=48000.)v.s->audio.failed=true;
    }
    static long __cdecl notify(long selector,long value,void*,double*){
        if(selector==1)return value>=2 && value<=5;
        if(selector==2)return 2;
        if(selector>=3 && selector<=5){
            Visit v;if(v.s)v.s->audio.failed=true;
            return 1;
        }
        return 0;
    }
    bool registered(CLSID &id)const{
        if(!*endpoint || wcschr(endpoint,L'\\') || wcslen(endpoint)>255)return false;
        wchar_t path[300]=L"SOFTWARE\\ASIO\\";
        if(wcscat_s(path,endpoint))return false;
        wchar_t text[40]{};
        DWORD size=sizeof text;
        // Only the named driver from the machine's architecture-specific
        // registration. Never load a library path from a game preference.
        return RegGetValueW(HKEY_LOCAL_MACHINE,path,L"CLSID",RRF_RT_REG_SZ,nullptr,text,&size)==ERROR_SUCCESS &&
               text[0]==L'{' && wcslen(text)==38 && SUCCEEDED(CLSIDFromString(text,&id));
    }
    void runAsio(){
        CLSID id{};
        Com<Driver> instance;
        if(!registered(id) || FAILED(CoCreateInstance(id,nullptr,CLSCTX_INPROC_SERVER,id,
                                                       reinterpret_cast<void**>(&instance.p))))return;
        driver=instance.p;
        if(!driver || !driver->init(window))return;
        long ins=0,outs=0,lo=0,hi=0,preferred=0,step=0;
        double hz=0.;
        if(driver->count(&ins,&outs)!=0 || outs<long(audio.channels) ||
           driver->rate(&hz)!=0 || hz!=48000. ||
           driver->sizes(&lo,&hi,&preferred,&step)!=0 || lo<1 ||
           preferred<lo || preferred>hi || preferred>long(maxPeriod))return;
        period=unsigned(preferred);
        for(unsigned i=0;i<audio.channels;++i){
            pins[i].index=long(i);
            PinInfo info{};
            info.index=long(i);
            if(driver->pin(&info)!=0 || info.input || info.index!=long(i))return;
            formats[i]=asioFormat(info.type);
            if(formats[i]==Format::Invalid)return;
        }
        Callbacks calls{swap,changed,notify,timed};
        if(driver->create(pins,long(audio.channels),preferred,&calls)!=0)return;
        bool valid=true;
        for(unsigned i=0;i<audio.channels;++i)for(auto *bank:pins[i].bank){
            if(!bank)valid=false;
            else std::memset(bank,0,period*stride(formats[i]));
        }
        long input=0,output=0;
        latency=driver->latencies(&input,&output)==0 && output>0 && output<48000?unsigned(output):period;
        signalReady=driver->ready()==0;
        Session *empty=nullptr;
        if(valid && owner.compare_exchange_strong(empty,this)){
            if(driver->start()==0){
                unsigned seen=0,stamp=GetTickCount();
                while(!stopping()){
                    const unsigned now=GetTickCount(),ticks=beats.load();
                    if(ticks!=seen){
                        seen=ticks;stamp=now;
                        if(!online.load())started();
                    }else if(now-stamp>1200)break;
                    MsgWaitForMultipleObjects(1,&quit.h,FALSE,25,QS_ALLINPUT);
                    MSG m;
                    for(int i=0;i<32 && PeekMessageW(&m,nullptr,0,0,PM_REMOVE);++i){
                        TranslateMessage(&m);DispatchMessageW(&m);
                    }
                }
                driver->stop();
            }
            owner=nullptr;
            while(callbacks.load())Sleep(1);
        }
        driver->dispose();
    }
    static unsigned __stdcall worker(void *ptr){
        auto &s=*static_cast<Session*>(ptr);
        HRESULT hr=CoInitializeEx(nullptr,s.asio?COINIT_APARTMENTTHREADED:COINIT_MULTITHREADED);
        if(SUCCEEDED(hr)){
            if(s.asio)s.runAsio();
            else {
                SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_ABOVE_NORMAL);
                s.wasapi();
            }
            CoUninitialize();
        }
        s.online=false;
        s.audio.failed=true;
        SetEvent(s.ready.h);
        return 0;
    }
};

} // namespace output_detail

// start/stop are serialized control operations. push is nonblocking and
// single-producer. Readers can overlap teardown, never the Device destructor.
struct Device {
private:
    using Session=output_detail::Session;
    mutable std::atomic<unsigned> readers{};
    std::atomic<Session*> live{};
    Session *session{};
    HANDLE thread{};
    struct View {
        const Device &device;
        Session *s;
        explicit View(const Device &d)noexcept:device(d){++d.readers;s=d.live.load();}
        ~View(){--device.readers;}
    };
public:
    Device()=default;
    Device(const Device&)=delete;
    Device& operator=(const Device&)=delete;
    ~Device(){stop();}
    bool start(bool asio,const wchar_t *endpoint,unsigned channels,unsigned sampleRate){
        stop();
        if(!channels || channels>output_detail::maxOutputs || sampleRate!=48000 ||
           (asio && (!endpoint || !*endpoint)) || (endpoint && wcsnlen(endpoint,1024)>=1024))return false;
        session=new(std::nothrow) Session;
        if(!session)return false;
        if(endpoint)wcscpy_s(session->endpoint,endpoint);
        session->asio=asio;
        session->audio.channels=channels;
        session->window=GetActiveWindow();
        if(!session->window)session->window=GetDesktopWindow();
        session->quit.h=CreateEventW(nullptr,TRUE,FALSE,nullptr);
        session->ready.h=CreateEventW(nullptr,TRUE,FALSE,nullptr);
        if(session->quit.h && session->ready.h)
            thread=reinterpret_cast<HANDLE>(_beginthreadex(nullptr,0,Session::worker,session,0,nullptr));
        if(!thread || WaitForSingleObject(session->ready.h,5000)!=WAIT_OBJECT_0 ||
           !session->online || session->audio.failed){
            stop();return false;
        }
        live=session;
        return true;
    }
    bool push(const float *src,unsigned frames)noexcept{
        View v(*this);
        return v.s && v.s->online && v.s->audio.put(src,frames);
    }
    bool healthy()const noexcept{
        View v(*this);return v.s && v.s->online && !v.s->audio.failed;
    }
    unsigned latencyFrames()const noexcept{
        View v(*this);return v.s?v.s->latency.load()+v.s->audio.depth():0;
    }
    unsigned droppedFrames()const noexcept{
        View v(*this);return v.s?v.s->audio.lost.load():0;
    }
    void stop(){
        live=nullptr;
        if(!session)return;
        if(thread){
            SetEvent(session->quit.h);
            WaitForSingleObject(thread,INFINITE);
            CloseHandle(thread);thread=nullptr;
        }
        while(readers.load())Sleep(1);
        delete session;
        session=nullptr;
    }
};
}
