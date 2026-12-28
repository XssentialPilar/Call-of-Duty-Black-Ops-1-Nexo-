#pragma once

#include "device.h"
#include <spatialaudioclient.h>

namespace spatial24 {
namespace objects_detail {
using namespace output_detail;

constexpr unsigned bed=8,maxDynamic=maxOutputs-bed;
constexpr AudioObjectType speakers[bed]={
    AudioObjectType_FrontLeft,AudioObjectType_FrontRight,AudioObjectType_FrontCenter,
    AudioObjectType_LowFrequency,AudioObjectType_BackLeft,AudioObjectType_BackRight,
    AudioObjectType_SideLeft,AudioObjectType_SideRight
};
constexpr AudioObjectType bedMask(){
    unsigned mask=0;
    for(auto type:speakers)mask|=unsigned(type);
    return AudioObjectType(mask);
}
struct Point {float x,y,z;};
struct PositionBlock {
    unsigned count;
    Point position[maxDynamic];
};

// Position data is published by the same release-store as its PCM. Use the
// last frame in a block as the storage key, so a partially consumed block
// cannot lose its metadata when the producer wraps.
struct Scene {
    Queue audio;
    PositionBlock blocks[capacity];
    std::uint16_t key[capacity]{};
    PositionBlock current{};
    float planes[maxOutputs][maxPeriod];
    bool put(const float *src,unsigned n,const float *xyz,unsigned count)noexcept{
        if((count && !xyz) || audio.channels<bed || count>audio.channels-bed)return false;
        for(unsigned i=0;i<count*3;++i)if(!std::isfinite(xyz[i]))return false;
        return audio.put(src,n,[&](unsigned w){
            const unsigned index=(w+n-1)%capacity;
            auto &meta=blocks[index];
            meta.count=count;
            for(unsigned i=0;i<count;++i)meta.position[i]={xyz[3*i],xyz[3*i+1],xyz[3*i+2]};
            for(unsigned i=0;i<n;++i)key[(w+i)%capacity]=std::uint16_t(index);
        });
    }
    bool pull(unsigned n)noexcept{
        current.count=0;
        unsigned used=0,previous=capacity;
        // Windows accepts one position per object per quantum. Use the last
        // position in the quantum in which that particular object was live.
        return audio.render(n,[&](unsigned i,unsigned k,float v,unsigned r){
            const auto &meta=blocks[key[r%capacity]];
            if(!k)used=meta.count;
            if(k>=bed && k-bed>=used)v=0;
            planes[k][i]=v;
            if(!k && previous!=key[r%capacity]){
                previous=key[r%capacity];
                for(unsigned j=0;j<used;++j)current.position[j]=meta.position[j];
                current.count=(std::max)(current.count,used);
            }
        });
    }
};

struct Stream {
    Scene scene;
    Event quit,ready,deviceEvent;
    std::atomic<bool> online{};
    std::atomic<unsigned> period{};
    Com<ISpatialAudioObject> objects[maxOutputs];
    unsigned last{};
    static bool pcmFormat(const WAVEFORMATEX &f){
        if(f.nSamplesPerSec!=48000 || f.nChannels!=1 || f.wBitsPerSample!=32 || f.nBlockAlign!=4)return false;
        if(f.wFormatTag==WAVE_FORMAT_IEEE_FLOAT)return true;
        if(f.wFormatTag!=WAVE_FORMAT_EXTENSIBLE || f.cbSize<22)return false;
        const auto &e=reinterpret_cast<const WAVEFORMATEXTENSIBLE&>(f);
        return IsEqualGUID(e.SubFormat,wave(1,Format::Float,4).SubFormat);
    }
    static bool chooseFormat(ISpatialAudioClient *client,WAVEFORMATEXTENSIBLE &fmt){
        Com<IAudioFormatEnumerator> formats;
        UINT32 total=0;
        if(FAILED(client->GetSupportedAudioObjectFormatEnumerator(&formats.p)) ||
           FAILED(formats.p->GetCount(&total)))return false;
        for(UINT32 i=0;i<total;++i){
            WAVEFORMATEX *f=nullptr;
            if(FAILED(formats.p->GetFormat(i,&f)) || !f)continue;
            const bool ok=pcmFormat(*f);
            if(ok){
                if(f->wFormatTag==WAVE_FORMAT_EXTENSIBLE)fmt=*reinterpret_cast<WAVEFORMATEXTENSIBLE*>(f);
                else fmt.Format=*f;
                fmt.Format.cbSize=f->wFormatTag==WAVE_FORMAT_EXTENSIBLE?22:0;
            }
            CoTaskMemFree(f);
            if(ok)return true;
        }
        return false;
    }
    bool update(ISpatialAudioObjectRenderStream *stream,unsigned n,unsigned free,unsigned wanted){
        if(!n || n>maxPeriod)return false;
        period=n;
        if(!scene.audio.channels){
            if(!free)return false;
            scene.audio.channels=bed+(std::min)(free,wanted);
        }
        const bool audio=scene.pull(n);
        const unsigned used=scene.current.count;
        if(used>last+free)return false;
        for(unsigned i=used;i<last;++i){
            auto &voice=objects[bed+i];
            if(voice.p)voice.p->SetEndOfStream(0);
            voice.clear();
        }
        for(unsigned i=0;i<bed+used;++i){
            auto &v=objects[i].p;
            if(!v && FAILED(stream->ActivateSpatialAudioObject(i<bed?speakers[i]:AudioObjectType_Dynamic,&v)))return false;
            if(i>=bed){
                const auto &p=scene.current.position[i-bed];
                if(FAILED(v->SetPosition(p.x,p.y,p.z)))return false;
            }
            BYTE *dst=nullptr;UINT32 bytes=0;
            if(FAILED(v->GetBuffer(&dst,&bytes)) || !dst || bytes!=n*sizeof(float))return false;
            if(audio)std::memcpy(dst,scene.planes[i],bytes);
            else std::memset(dst,0,bytes);
        }
        last=used;
        return true;
    }
    void run(){
        Com<IMMDeviceEnumerator> api;
        Com<IMMDevice> endpoint;
        Com<ISpatialAudioClient> client;
        Com<ISpatialAudioObjectRenderStream> stream;
        if(FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_INPROC_SERVER,
                                   __uuidof(IMMDeviceEnumerator),reinterpret_cast<void**>(&api.p))) ||
           FAILED(api.p->GetDefaultAudioEndpoint(eRender,eConsole,&endpoint.p)) ||
           FAILED(endpoint.p->Activate(__uuidof(ISpatialAudioClient),CLSCTX_INPROC_SERVER,nullptr,
                                       reinterpret_cast<void**>(&client.p))))return;
        WAVEFORMATEXTENSIBLE fmt{};
        UINT32 dynamic=0;
        AudioObjectType mask{};
        if(FAILED(client.p->GetMaxDynamicObjectCount(&dynamic)) || !dynamic ||
           FAILED(client.p->GetNativeStaticObjectTypeMask(&mask)) ||
           (unsigned(mask)&unsigned(bedMask()))!=unsigned(bedMask()) ||
           !chooseFormat(client.p,fmt))return;
        const UINT32 wanted=(std::min)(dynamic,maxDynamic);
        SpatialAudioObjectRenderStreamActivationParams params{
            &fmt.Format,bedMask(),0,wanted,AudioCategory_GameEffects,deviceEvent.h,nullptr};
        PROPVARIANT parameter{};
        parameter.vt=VT_BLOB;
        parameter.blob.cbSize=sizeof params;
        parameter.blob.pBlobData=reinterpret_cast<BYTE*>(&params);
        if(FAILED(client.p->ActivateSpatialAudioStream(&parameter,__uuidof(ISpatialAudioObjectRenderStream),
                                                       reinterpret_cast<void**>(&stream.p))) ||
           FAILED(stream.p->Start()))return;
        const HANDLE events[]{quit.h,deviceEvent.h};
        while(!scene.audio.failed && WaitForMultipleObjects(2,events,FALSE,1000)==WAIT_OBJECT_0+1){
            UINT32 free=0,n=0;
            if(FAILED(stream.p->BeginUpdatingAudioObjects(&free,&n)))break;
            const bool ok=update(stream.p,n,free,wanted);
            if(FAILED(stream.p->EndUpdatingAudioObjects()) || !ok)break;
            if(!online.load()){online=true;SetEvent(ready.h);}
        }
        stream.p->Stop();
        for(auto &voice:objects)voice.clear();
    }
    static unsigned __stdcall worker(void *ptr){
        auto &s=*static_cast<Stream*>(ptr);
        if(SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED))){
            SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_ABOVE_NORMAL);
            s.run();
            CoUninitialize();
        }
        s.online=false;s.scene.audio.failed=true;
        SetEvent(s.ready.h);
        return 0;
    }
};
}

struct WinObjects {
private:
    using Stream=objects_detail::Stream;
    mutable std::atomic<unsigned> readers{};
    std::atomic<Stream*> live{};
    Stream *state{};
    HANDLE thread{};
    struct View {
        const WinObjects &device;
        Stream *s;
        explicit View(const WinObjects &d)noexcept:device(d){++d.readers;s=d.live.load();}
        ~View(){--device.readers;}
    };
public:
    WinObjects()=default;
    WinObjects(const WinObjects&)=delete;
    WinObjects& operator=(const WinObjects&)=delete;
    ~WinObjects(){stop();}
    bool start(){
        stop();
        state=new(std::nothrow) Stream;
        if(!state)return false;
        state->quit.h=CreateEventW(nullptr,TRUE,FALSE,nullptr);
        state->ready.h=CreateEventW(nullptr,TRUE,FALSE,nullptr);
        state->deviceEvent.h=CreateEventW(nullptr,FALSE,FALSE,nullptr);
        if(state->quit.h && state->ready.h && state->deviceEvent.h)
            thread=reinterpret_cast<HANDLE>(_beginthreadex(nullptr,0,Stream::worker,state,0,nullptr));
        if(!thread || WaitForSingleObject(state->ready.h,5000)!=WAIT_OBJECT_0 ||
           !state->online || state->scene.audio.failed){stop();return false;}
        live=state;
        return true;
    }
    bool push(const float *pcm,unsigned frames,const float *xyz,unsigned activeObjects)noexcept{
        View v(*this);return v.s && v.s->online && v.s->scene.put(pcm,frames,xyz,activeObjects);
    }
    unsigned objects()const noexcept{
        View v(*this);return v.s?v.s->scene.audio.channels-objects_detail::bed:0;
    }
    bool healthy()const noexcept{
        View v(*this);return v.s && v.s->online && !v.s->scene.audio.failed;
    }
    unsigned latencyFrames()const noexcept{
        View v(*this);return v.s?v.s->period.load()+v.s->scene.audio.depth():0;
    }
    unsigned droppedFrames()const noexcept{
        View v(*this);return v.s?v.s->scene.audio.lost.load():0;
    }
    void stop(){
        live=nullptr;
        if(!state)return;
        if(thread){
            SetEvent(state->quit.h);
            WaitForSingleObject(thread,INFINITE);
            CloseHandle(thread);thread=nullptr;
        }
        while(readers.load())Sleep(1);
        delete state;state=nullptr;
    }
};
}
