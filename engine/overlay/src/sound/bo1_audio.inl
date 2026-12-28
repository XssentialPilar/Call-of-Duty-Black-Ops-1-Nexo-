// WASAPI objects live on one MTA thread. The XAudio2 callback only writes
// fixed-size PCM blocks. It must never allocate, wait, enumerate or do I/O.
#include "bo1_audio.h"
#include "snd_dsp.h"
#include "snd_occlusion.h"
#include <cgame/cg_compass.h>
#include <atomic>
#include <mutex>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>
#include <process.h>
#include <cstdio>

namespace PlayerAudio {
static constexpr unsigned frames=480, ringSize=8;
static bool testing(){
    static const bool yes=N4_BackgroundTest() && std::getenv("NEXO_QA_AUDIO");
    return yes;
}
struct Stereo {
    unsigned mask,len;
    float pcm[frames*2];
};
struct Queue {
    std::atomic<unsigned> head{},tail{},active{},delivered{};
    Stereo blocks[ringSize]{};
    unsigned offset{};
    void put(const float *samples,unsigned n){
        const unsigned mask=active.load(std::memory_order_acquire);
        if(!mask || !n || n>frames)return;
        unsigned h=head.load(std::memory_order_relaxed);
        if(h-tail.load(std::memory_order_acquire)>=ringSize)return;
        auto &b=blocks[h%ringSize];
        b.mask=mask;b.len=n;
        if(samples)memcpy(b.pcm,samples,n*2*sizeof(float));
        else memset(b.pcm,0,n*2*sizeof(float));
        head.store(h+1,std::memory_order_release);
    }
    void discard(){
        delivered=0;
        offset=0;tail.store(head.load(std::memory_order_acquire),std::memory_order_release);
    }
    unsigned get(float *out,unsigned want,unsigned mask,float &peak){
        unsigned t=tail.load(std::memory_order_relaxed),used=0;
        const unsigned h=head.load(std::memory_order_acquire);
        if(h-t>4){t=h-2;offset=0;}
        while(used<want && t!=h){
            const auto &b=blocks[t%ringSize];
            if(b.mask!=mask){++t;offset=0;continue;}
            unsigned n=(std::min)(want-used,b.len-offset);
            for(unsigned i=0;i<n*2;++i){
                float x=b.pcm[2*offset+i];
                if(!std::isfinite(x))x=0.f;
                peak=(std::max)(peak,fabsf(x));
                out[2*used+i]=x;
            }
            used+=n;offset+=n;
            if(offset==b.len){offset=0;++t;}
        }
        tail.store(t,std::memory_order_release);
        if(used<want)memset(out+2*used,0,(want-used)*2*sizeof(float));
        return used;
    }
} queues[4];
struct Device : Item {std::wstring id;int gain=100;bool adjusted=false;};
static bool equalEndpoint(const std::wstring &a,const std::wstring &b);
struct Settings {
    std::vector<Device> devices;
    std::wstring selected[4];
    unsigned seats{},waiting{},listGeneration{1};
    DWORD until[4]{};
    int find(const std::wstring &id)const{
        for(int i=0;i<int(devices.size());++i)if(equalEndpoint(devices[i].id,id))return i;
        return -1;
    }
    int index(int k)const{return selected[k].empty()?0:(std::max)(0,find(selected[k]));}
};
static Settings shared,front;
static std::mutex lock;
static std::atomic<unsigned> serial{1},routing{},badBus{},qaSound{},qaWrote{},qaDiff{},qaNative{},qaWorld{},qaPrivate{};
static unsigned version;
static std::atomic<bool> rescan{},stopping{},muted{},frontActive{};
static HANDLE worker,wakeup;
// Publish the five four-seat groups and the native endpoint's gain together.
// A route change must never apply a different device's boost to the master.
static constexpr unsigned gainShift=20,groupBits=(1u<<gainShift)-1;
static unsigned routeState(unsigned groups,unsigned gain){
    return groups ? (groups&groupBits) | ((std::min)(gain,250u)<<gainShift) : 0u;
}
static unsigned maskAt(unsigned map,int i){return (map>>(4*i))&15u;}
static void notify(){if(wakeup)SetEvent(wakeup);}
static void sync(){
    if(version==serial.load())return;
    std::lock_guard<std::mutex> hold(lock);
    version=serial.load();front=shared;
}
void scan(){rescan=true;notify();}
int count(){return int(front.devices.size());}
// An acknowledgement or another player's selection must not move the cursor.
unsigned revision(){return front.listGeneration;}
int current(int k){return k>=0 && k<4?front.index(k):0;}
const Item &item(int i){return front.devices[i];}
bool pending(int k){
    if(unsigned(k)>=front.seats)return false;
    const unsigned seat=1u<<k,map=routing.load();
    if(front.waiting&seat)return true;
    if(map&seat)return false;
    for(int j=0;j<4;++j){
        const auto group=maskAt(map,j+1);
        if(group&seat)return queues[j].delivered.load()!=group;
    }
    return true;
}
bool error(int k){return front.until[k] && int(front.until[k]-GetTickCount())>0;}
int level(int k){
    const int i=current(k);
    return unsigned(i)<front.devices.size()?front.devices[i].gain:100;
}
void adjust(int k,int direction){
    if(unsigned(k)>=front.seats || front.devices.empty() || pending(k))return;
    const auto &id=front.devices[current(k)].id;
    {
        std::lock_guard<std::mutex> hold(lock);
        const int i=shared.find(id);
        if(i<0)return;
        auto &value=shared.devices[i].gain;
        value=(std::max)(0,(std::min)(250,value+direction*10));
        shared.devices[i].adjusted=true;
        ++serial;
    }
    sync();notify();
}
void choose(int k,int i){
    if(unsigned(k)>=front.seats || unsigned(i)>=front.devices.size())return;
    {
        std::lock_guard<std::mutex> hold(lock);
        if(shared.find(front.devices[i].id)<0){
            shared.until[k]=GetTickCount()+6500;++serial;return;
        }
        shared.selected[k]=front.devices[i].id;
        shared.until[k]=0;shared.waiting|=1u<<k;++serial;
    }
    sync();notify();
}
static std::wstring nativeId;
static void fallback(int k){
    shared.selected[k].clear();
    // An empty choice follows the live Windows default, not the boot index.
    shared.until[k]=GetTickCount()+6500;
}
template<class T> static void drop(T *&p){if(p)p->Release();p=nullptr;}
static std::wstring deviceId(IMMDevice *device){
    LPWSTR raw=nullptr;
    if(!device || FAILED(device->GetId(&raw)) || !raw)return {};
    std::wstring id(raw);CoTaskMemFree(raw);return id;
}
// XAudio 2.7 caches an enum ordinal. Always resolve the endpoint ID on
// the actual engine instance, as the saved ordinal can point to another jack.
static std::wstring systemOutput(IMMDeviceEnumerator *api){
    IMMDevice *d=nullptr;
    if(FAILED(api->GetDefaultAudioEndpoint(eRender,eConsole,&d)))
        api->GetDefaultAudioEndpoint(eRender,eMultimedia,&d);
    auto id=deviceId(d);
    drop(d);
    return id;
}
static bool equalEndpoint(const std::wstring &a,const std::wstring &b){
    if(a.empty() || b.empty())return false;
    if(!_wcsicmp(a.c_str(),b.c_str()))return true;
    // Some legacy drivers return just the endpoint GUID.
    const size_t x=a.rfind(L'{'),y=b.rfind(L'{');
    return x!=std::wstring::npos && y!=std::wstring::npos &&
        a.size()-x==38 && b.size()-y==38 && !_wcsicmp(a.c_str()+x,b.c_str()+y);
}
#ifndef XAUDIO2_DLL
static int startupDevice(int fallback,const int *indices,int n){
    nativeId.clear();
    if(!indices || n<=0 || !g_sd.xa2)return 0;
    IMMDeviceEnumerator *api=nullptr;
    std::wstring id;
    if(SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_INPROC_SERVER,
        __uuidof(IMMDeviceEnumerator),(void**)&api))){
        id=systemOutput(api);drop(api);
    }
    int row=-1,system=-1;
    for(int j=0;j<n;++j){
        XAUDIO2_DEVICE_DETAILS d{};
        if(FAILED(g_sd.xa2->GetDeviceDetails(indices[j],&d)))continue;
        if(equalEndpoint(d.DeviceID,id)){row=j;break;}
        if((d.Role&DefaultConsoleDevice)!=0)system=j;
    }
    if(row<0)row=system>=0?system:fallback;
    if(row<0 || row>=n)row=0;
    XAUDIO2_DEVICE_DETAILS actual{};
    if(SUCCEEDED(g_sd.xa2->GetDeviceDetails(indices[row],&actual))){
        nativeId=actual.DeviceID;
        if(testing()){
            char name[192]{},note[320]{};
            WideCharToMultiByte(CP_ACP,0,actual.DisplayName,-1,name,sizeof name,nullptr,nullptr);
            snprintf(note,sizeof note,"Audio startup previous=%d current=%d WindowsMatch=%d %s",
                fallback,row,int(equalEndpoint(nativeId,id)),name);
            BO1_Trace(note);
        }
    }
    return row;
}
#endif
static bool playable(IMMDevice *device){
    DWORD state=0;
    if(FAILED(device->GetState(&state)) || state!=DEVICE_STATE_ACTIVE)return false;
    IMMEndpoint *endpoint=nullptr;
    if(FAILED(device->QueryInterface(__uuidof(IMMEndpoint),(void**)&endpoint)))return false;
    EDataFlow flow=eAll;
    const HRESULT hd=endpoint->GetDataFlow(&flow);drop(endpoint);
    if(FAILED(hd) || flow!=eRender)return false;
    IAudioClient *client=nullptr;
    if(FAILED(device->Activate(__uuidof(IAudioClient),CLSCTX_INPROC_SERVER,nullptr,(void**)&client)))return false;
    WAVEFORMATEX *mix=nullptr;
    const bool ok=SUCCEEDED(client->GetMixFormat(&mix)) && mix && mix->nChannels &&
        mix->nSamplesPerSec && mix->nBlockAlign;
    CoTaskMemFree(mix);drop(client);
    return ok;
}
static bool enumerate(IMMDeviceEnumerator *api){
    IMMDeviceCollection *collection=nullptr;
    if(FAILED(api->EnumAudioEndpoints(eRender,DEVICE_STATE_ACTIVE,&collection))){
        std::lock_guard<std::mutex> hold(lock);
        // An enumeration failure is not an unplug event. Existing streams
        // continue, and the render clients still report invalidation directly.
        return false;
    }
    const std::wstring base=systemOutput(api);
    std::vector<Device> list;
    UINT n=0;
    if(FAILED(collection->GetCount(&n))){drop(collection);return false;}
    for(UINT i=0;i<n;++i){
        IMMDevice *d=nullptr;
        if(FAILED(collection->Item(i,&d)))continue;
        Device dev{};dev.id=deviceId(d);dev.primary=equalEndpoint(dev.id,base);
        if(dev.id.empty() || !playable(d) ||
           std::any_of(list.begin(),list.end(),[&](const Device &seen){return equalEndpoint(dev.id,seen.id);})){
            drop(d);continue;
        }
        IPropertyStore *props=nullptr;
        if(SUCCEEDED(d->OpenPropertyStore(STGM_READ,&props))){
            static const PROPERTYKEY friendly={{0xa45c254e,0xdf1c,0x4efd,{0x80,0x20,0x67,0xd1,0x46,0xa8,0x50,0xe0}},14};
            PROPVARIANT v{};
            if(SUCCEEDED(props->GetValue(friendly,&v)) && v.vt==VT_LPWSTR && v.pwszVal)
                WideCharToMultiByte(CP_ACP,0,v.pwszVal,-1,dev.name,sizeof dev.name,nullptr,nullptr);
            PropVariantClear(&v);drop(props);
        }
        if(dev.name[0])list.push_back(dev);
        drop(d);
    }
    drop(collection);
    std::sort(list.begin(),list.end(),[](const Device &a,const Device &b){
        if(a.primary!=b.primary)return a.primary;
        const int order=_stricmp(a.name,b.name);
        return order?order<0:a.id<b.id;
    });
    if(!list.empty() && !list[0].primary){
        auto first=std::find_if(list.begin(),list.end(),[](const Device &d){return equalEndpoint(d.id,nativeId);});
        if(first!=list.end())std::iter_swap(first,list.begin());
    }
    std::lock_guard<std::mutex> hold(lock);
    bool same=list.size()==shared.devices.size();
    for(size_t i=0;same && i<list.size();++i)
        same=list[i].id==shared.devices[i].id && list[i].primary==shared.devices[i].primary && !strcmp(list[i].name,shared.devices[i].name);
    if(same)return true;
    for(auto &d:list){
        const int old=shared.find(d.id);
        d.adjusted=old>=0 && shared.devices[old].adjusted;
        d.gain=old>=0?shared.devices[old].gain:100;
        // A secondary output promoted by Windows should start at unity,
        // unless the player explicitly chose a gain for that endpoint.
        if(!d.adjusted)d.gain=100;
    }
    shared.devices.swap(list);++shared.listGeneration;
    for(int k=0;k<4;++k)if(!shared.selected[k].empty()){
        const int index=shared.find(shared.selected[k]);
        if(index<0)fallback(k);

    }
    if(testing())for(auto &d:shared.devices){
        char s[256];snprintf(s,sizeof s,"Audio endpoint default=%d %s",int(d.primary),d.name);BO1_Trace(s);
    }
    ++serial;return true;
}
struct Endpoint {
    std::wstring id;
    IAudioClient *client{};
    IAudioRenderClient *render{};
    HANDLE ready{};
    UINT32 capacity{};
    std::atomic<unsigned> mask{};
    std::atomic<int> gain{100};
    float applied=1.f;
    int slot{};
    HANDLE thread{};
    bool started{};
    // Separate MTA render loops keep an existing endpoint fed during another
    // endpoint's slow IMMDevice::Activate, enumeration or removal.
    static unsigned __stdcall stream(void *raw){
        auto &p=*static_cast<Endpoint*>(raw);
        const HRESULT init=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
        HRESULT hr=init;
        if(SUCCEEDED(init)){
            while(p.mask.load()){
                if(p.started)WaitForSingleObject(p.ready,20);else Sleep(3);
                const unsigned active=p.mask.load();
                if(!active)break;
                hr=p.pump(active);
                if(FAILED(hr))break;
            }
            CoUninitialize();
        }
        if(FAILED(hr) && p.mask.load()){
            badBus.fetch_or(1u<<p.slot);
            notify();
        }
        return 0;
    }
    void close(){
        mask=0;
        if(thread){
            SetEvent(ready);
            WaitForSingleObject(thread,INFINITE);
            CloseHandle(thread);thread=nullptr;
        }
        if(client && started)client->Stop();
        drop(render);drop(client);if(ready)CloseHandle(ready);
        ready=nullptr;id.clear();mask=0;started=false;
    }
    HRESULT open(IMMDeviceEnumerator *api,const std::wstring &name,unsigned group,int index){
        IMMDevice *dev=nullptr;
        HRESULT hr=api->GetDevice(name.c_str(),&dev);
        if(FAILED(hr))return hr;
        hr=dev->Activate(__uuidof(IAudioClient),CLSCTX_INPROC_SERVER,nullptr,(void**)&client);
        drop(dev);if(FAILED(hr))return hr;
        WAVEFORMATEX fmt{WAVE_FORMAT_IEEE_FLOAT,2,48000,48000*8,8,32,0};
        const DWORD flags=AUDCLNT_STREAMFLAGS_EVENTCALLBACK|AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM|
            AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY|AUDCLNT_STREAMFLAGS_NOPERSIST;
        hr=client->Initialize(AUDCLNT_SHAREMODE_SHARED,flags,400000,0,&fmt,nullptr);
        if(FAILED(hr))return hr;
        ready=CreateEventW(nullptr,FALSE,FALSE,nullptr);
        if(!ready)return E_FAIL;
        if(FAILED(hr=client->SetEventHandle(ready)) ||
           FAILED(hr=client->GetBufferSize(&capacity)) ||
           FAILED(hr=client->GetService(__uuidof(IAudioRenderClient),(void**)&render)))return hr;
        id=name;slot=index;mask=group;applied=.01f*gain.load();
        thread=(HANDLE)_beginthreadex(nullptr,0,stream,this,0,nullptr);
        return thread?S_OK:E_FAIL;
    }
    HRESULT pump(unsigned group){
        auto &q=queues[slot];
        if(!started && q.head.load()==q.tail.load())return S_OK;
        UINT32 queued=0;
        HRESULT hr=client->GetCurrentPadding(&queued);
        if(FAILED(hr))return hr;
        UINT32 target=(std::min)(capacity,UINT32(960));
        if(queued>=target)return S_OK;
        const UINT32 n=target-queued;
        BYTE *dst=nullptr;
        hr=render->GetBuffer(n,&dst);
        if(FAILED(hr))return hr;
        float peak=0.f;
        const unsigned got=q.get(reinterpret_cast<float*>(dst),n,group,peak);
        // Only the seat volume ramp follows BO1's native master profile.
        auto *samples=reinterpret_cast<float*>(dst);
        const float end=.01f*gain.load();
        for(unsigned i=0;i<got;++i){
            const float amp=applied+(end-applied)*float(i+1)/got;
            samples[2*i]*=amp;
            samples[2*i+1]*=amp;
        }
        applied=end;
        const bool silence=!got || mask.load()!=group || muted.load() || N4_BackgroundTest();
        hr=render->ReleaseBuffer(n,silence?AUDCLNT_BUFFERFLAGS_SILENT:0);
        if(SUCCEEDED(hr) && !started){hr=client->Start();started=SUCCEEDED(hr);}
        if(SUCCEEDED(hr) && started && got && mask.load()==group)q.delivered=group;
        if(SUCCEEDED(hr) && got && testing()){
            qaWrote.fetch_or(group);
            if(peak>.00001f)qaSound.fetch_or(group);
        }
        return hr;
    }
};
static void reportError(int slot,Endpoint &p,HRESULT hr){
    queues[slot].active=0;
    {
        std::lock_guard<std::mutex> hold(lock);
        for(unsigned k=0;k<shared.seats;++k)
            if(!p.id.empty() && (shared.selected[k]==p.id ||
               (shared.selected[k].empty() && !shared.devices.empty() && shared.devices.front().id==p.id)))fallback(k);
        ++serial;
    }
    char s[100];snprintf(s,sizeof s,"Audio fallback slot=%d hr=0x%08lx",slot,hr);BO1_Trace(s);
    p.close();queues[slot].discard();rescan=true;
}
static unsigned __stdcall run(void*){
    const HRESULT init=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    IMMDeviceEnumerator *api=nullptr;
    if(FAILED(init))return 1;
    if(FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_INPROC_SERVER,
                               __uuidof(IMMDeviceEnumerator),(void**)&api))){
        CoUninitialize();return 1;
    }
    Endpoint outputs[4];
    unsigned seen=0;DWORD next=0;
    std::wstring unavailable;
    DWORD retry=0;
    while(!stopping.load()){
        const DWORD now=GetTickCount();
        if(rescan.exchange(false) || !next || int(now-next)>=0){
            if(serial.load()!=seen || routing.load() || frontActive.load())enumerate(api);
            next=now+2600;
        }
        const unsigned failed=badBus.exchange(0);
        for(int j=0;j<4;++j)if(failed&(1u<<j))reportError(j,outputs[j],E_FAIL);
        if(!unavailable.empty() && int(now-retry)>=0){unavailable.clear();seen=0;}
        if(seen!=serial.load()){
            Settings snap;
            {std::lock_guard<std::mutex> hold(lock);snap=shared;seen=serial.load();}
            unsigned mask[4]{},native=0;
            const int mainIndex=snap.find(nativeId);
            const unsigned gain=mainIndex>=0?unsigned(snap.devices[mainIndex].gain):100u;
            std::wstring desired[4];
            // Follow Windows until the player explicitly picks a device.
            // A physical endpoint may have only one mix, even after hotplug.
            for(unsigned k=0;k<snap.seats;++k){
                auto &id=snap.selected[k];
                const int index=id.empty()?(snap.devices.empty()?-1:0):snap.find(id);
                // XAudio owns this physical endpoint until the engine closes.
                // Keep its surround mix. A second stereo client would flatten
                // it and play it twice during a default-device transition.
                if(index<0 || index==mainIndex)id.clear();
                else id=snap.devices[index].id;
                if(equalEndpoint(id,unavailable) && snap.until[k])id.clear();
            }
            // Retain active endpoints in their original slots even if the
            // first player on an endpoint leaves, rejoins or changes order.
            for(int j=0;j<4;++j)if(!outputs[j].id.empty())
                for(unsigned k=0;k<snap.seats;++k)
                    if(snap.selected[k]==outputs[j].id)desired[j]=outputs[j].id;
            for(unsigned k=0;k<snap.seats;++k){
                const auto &id=snap.selected[k];
                if(id.empty()){native|=1u<<k;continue;}
                int j=0;
                while(j<4 && desired[j]!=id)++j;
                if(j==4){
                    j=0;while(j<4 && !desired[j].empty())++j;
                    if(j==4){native|=1u<<k;continue;}
                    desired[j]=id;
                }
                mask[j]|=1u<<k;
            }
            unsigned map=native;
            for(int j=0;j<4;++j){
                auto &p=outputs[j];
                const int index=snap.find(desired[j]);
                if(index>=0)p.gain=snap.devices[index].gain;
                if(p.id!=desired[j]){
                    queues[j].active=0;
                    p.close();queues[j].discard();
                    if(!desired[j].empty()){
                        const HRESULT hr=p.open(api,desired[j],mask[j],j);
                        if(FAILED(hr)){
                            unavailable=desired[j];retry=GetTickCount()+4500;
                            p.id=desired[j];reportError(j,p,hr);map|=mask[j];continue;
                        }
                        if(testing()){
                            char msg[100];snprintf(msg,sizeof msg,"Audio WASAPI opened bus=%d mask=%u",j,mask[j]);
                            BO1_Trace(msg);
                        }
                    }
                }else if(p.mask.load()!=mask[j]){
                    p.mask=mask[j];queues[j].delivered=0;
                }
                map|=mask[j]<<(4*(j+1));
            }
            routing.store(routeState(map,gain));
            std::lock_guard<std::mutex> hold(lock);
            if(seen==serial.load() && shared.waiting){shared.waiting=0;seen=++serial;}
        }
        WaitForSingleObject(wakeup,500);
    }
    for(auto &p:outputs)p.close();
    drop(api);CoUninitialize();return 0;
}
void frame(bool requested,int seats){
    if(requested && !worker && g_sd.masterVoice){
        stopping=false;
        wakeup=CreateEventW(nullptr,FALSE,FALSE,nullptr);
        if(wakeup)worker=(HANDLE)_beginthreadex(nullptr,0,run,nullptr,0,nullptr);
        if(!worker && wakeup){CloseHandle(wakeup);wakeup=nullptr;}
    }
    if(!worker)return;
    sync();
    const unsigned n=requested && seats>1?unsigned((std::min)(4,seats)):0;
    frontActive=n!=0;
    if(n!=front.seats){
        std::lock_guard<std::mutex> hold(lock);
        for(unsigned k=n;k<4;++k){shared.selected[k].clear();shared.until[k]=0;}
        shared.seats=n;++serial;rescan=true;notify();
    }
    sync();
}
static void stopWorker(){
    if(worker){
        stopping=true;notify();WaitForSingleObject(worker,INFINITE);CloseHandle(worker);
        CloseHandle(wakeup);worker=wakeup=nullptr;
    }
    routing=0;badBus=0;
    {std::lock_guard<std::mutex> hold(lock);shared.seats=0;shared.waiting=0;++serial;}
    for(auto &q:queues){q.active=0;q.discard();}
}

// A separate dry bus and a separate reverb return for each distinct
// destination. Source decoding, loop points, pitch and stream ownership
// stay in XAudio2. A silent in-place effect bridges to a different clock.
static XAPO_REGISTRATION_PROPERTIES tapProperties={
    {0x983b31a7,0x1b20,0x4d39,{0xa5,0xec,0xb4,0x6f,0x39,0xf3,0x88,0x47}},
    L"Nexo player mix",L"Nexo",1,0,
    XAPO_FLAG_CHANNELS_MUST_MATCH|XAPO_FLAG_FRAMERATE_MUST_MATCH|XAPO_FLAG_BITSPERSAMPLE_MUST_MATCH|
    XAPO_FLAG_BUFFERCOUNT_MUST_MATCH|XAPO_FLAG_INPLACE_SUPPORTED|XAPO_FLAG_INPLACE_REQUIRED,1,1,1,1
};
struct Tap final:CXAPOBase{
    int slot;
    explicit Tap(int j):CXAPOBase(&tapProperties),slot(j){}
    void STDMETHODCALLTYPE Process(UINT32,const XAPO_PROCESS_BUFFER_PARAMETERS *in,
                                   UINT32,XAPO_PROCESS_BUFFER_PARAMETERS *out,BOOL)override{
        const UINT32 n=in->ValidFrameCount;
        queues[slot].put(in->BufferFlags==XAPO_BUFFER_VALID?(const float*)in->pBuffer:nullptr,n);
        out->ValidFrameCount=n;out->BufferFlags=XAPO_BUFFER_SILENT;
        if(out->pBuffer)memset(out->pBuffer,0,n*2*sizeof(float));
    }
};
// The stock master writes to shared meters and the cinematic encoder.
// Keep its DSP and dynamics, with private history and metering for each bus.
struct Master final: SDXA2MasterBusEffect {
    snd_dsp_meters meters[2]{};
    void Process(unsigned channels,unsigned n,float *data)override{
        for(unsigned i=0;i<channels;++i)
            SND_DspFxMasterSingleChannel(n,float(frameRate),data+n*i,&params,&state[i],&meters[i]);
    }
};
struct Compressor final: SDXA2MasterNoVoiceBusEffect {
    snd_dsp_meters meters[2]{};
    void Process(unsigned channels,unsigned n,float *data)override{
        for(unsigned i=0;i<channels;++i)
            SND_DspFxMasterNoVoiceSingleChannel(n,float(frameRate),data+n*i,&params,&state[i],&meters[i]);
    }
};
struct Bus {
    IXAudio2SubmixVoice *master{},*dry{},*wet{};
    Master nativeMaster;
    Compressor compressor;
    SDXA2RadverbEffect effect;
    bool create(int slot){
        if(master && dry && wet)return true;
        memset(&effect.state,0,sizeof effect.state);
        memset(nativeMaster.state,0,sizeof nativeMaster.state);
        memset(compressor.state,0,sizeof compressor.state);
        XAUDIO2_SEND_DESCRIPTOR dest{0,g_sd.masterVoice};
        XAUDIO2_VOICE_SENDS sends{1,&dest};
        auto *capture=new Tap(slot);
        XAUDIO2_EFFECT_DESCRIPTOR fx[]={{static_cast<CXAPOBase*>(&nativeMaster),TRUE,2},{capture,TRUE,2}};
        XAUDIO2_EFFECT_CHAIN chain{2,fx};
        HRESULT hr=g_sd.xa2->CreateSubmixVoice(&master,2,48000,0,3,&sends,&chain);
        capture->Release();
        if(FAILED(hr))return false;
        // XAudio2 has no implicit matrix for a destination above 8 channels.
        // Tap already publishes this mix to WASAPI. Its clock connection to
        // the primary output must never duplicate the player's audio there.
        const unsigned channels=g_sd.masterVoiceDetails.InputChannels;
        if(channels>8){
            const float silent[2*XAUDIO2_MAX_AUDIO_CHANNELS]{};
            if(channels>XAUDIO2_MAX_AUDIO_CHANNELS ||
               FAILED(master->SetOutputMatrix(g_sd.masterVoice,2,channels,silent,0))){
                release();return false;
            }
        }
        dest.pOutputVoice=master;
        fx[0].pEffect=static_cast<CXAPOBase*>(&compressor);
        chain.EffectCount=1;
        hr=g_sd.xa2->CreateSubmixVoice(&dry,2,48000,0,2,&sends,&chain);
        if(FAILED(hr)){release();return false;}
        dest.pOutputVoice=dry;
        fx[0].pEffect=static_cast<CXAPOBase*>(&effect);
        fx[0].OutputChannels=4;
        hr=g_sd.xa2->CreateSubmixVoice(&wet,4,48000,0,1,&sends,&chain);
        const float stereo[8]={0,0,0,1, 0,1,0,0};
        if(FAILED(hr) || FAILED(wet->SetOutputMatrix(dry,4,2,stereo,0))){
            release();return false;
        }
        return true;
    }
    void update(unsigned mask){
        auto rv=g_sd.radverbParams;
        for(int k=0;k<4;++k)if(mask==(1u<<k) && g_snd.listeners[k].active){
            const auto &axis=g_snd.listeners[k].orient.axis[0];
            rv.angle=atan2f(axis[0],axis[1])+3.1415927f;
        }
        wet->SetEffectParameters(0,&rv,sizeof rv,0);
        dry->SetEffectParameters(0,&g_sd.novoiceParams,sizeof g_sd.novoiceParams,0);
        master->SetEffectParameters(0,&g_sd.masterParams,sizeof g_sd.masterParams,0);
    }
    void release(){
        if(wet)wet->DestroyVoice();
        if(dry)dry->DestroyVoice();
        if(master)master->DestroyVoice();
        wet=dry=master=nullptr;
    }
} buses[4];
static unsigned graph[SND_MAX_VOICES],activeMap;
static unsigned nativeGain=100;
static void shutdown(){
    stopWorker();
    for(auto &b:buses)b.release();
    activeMap=0;nativeGain=100;memset(graph,0,sizeof graph);
}
static void begin(){
    const unsigned state=routing.load();
    unsigned next=state&groupBits;
    if(!next && !activeMap && nativeGain==100)return;
    for(int j=0;j<4;++j){
        unsigned mask=maskAt(next,j+1);
        if(mask){
            if(!buses[j].create(j)){
                next=(next&~(15u<<(4*(j+1))))|mask;
                badBus.fetch_or(1u<<j);mask=0;notify();
            }else buses[j].update(mask);
        }
        if(queues[j].active.load()!=mask)queues[j].active=0;
    }
    // The auxiliary taps feed the mastering voice independently. Mute only
    // the legacy bus, including lingering reverb and voices during a handoff.
    // Keep Windows volume and the native mix profile untouched. Return
    // to unity when split-screen closes, even after a muted native route.
    const unsigned gain=!next?100u:((next&15u)?state>>gainShift:0u);
    if(g_sd.masterBus && gain!=nativeGain && SUCCEEDED(g_sd.masterBus->SetVolume(.01f*gain)))
        spatial24::engine.percent=nativeGain=gain;
    if(testing() && next!=activeMap){
        char s[160];snprintf(s,sizeof s,"Audio mix native=%u buses=%u,%u,%u,%u listeners=%u",
            next&15,maskAt(next,1),maskAt(next,2),maskAt(next,3),maskAt(next,4),SND_ActiveListenerCount());
        BO1_Trace(s);
    }
    activeMap=next;
}
// Publish changed assignments after the voice matrices, never during an
// update. Drain unused submixes only once all sources have disconnected.
void finish(){
    for(int j=0;j<4;++j)if(buses[j].master){
        const unsigned mask=maskAt(activeMap,j+1);
        if(mask){
            if(!queues[j].active.load())queues[j].active=mask;
        }else{
            bool attached=false;
            for(auto bits:graph)if(bits&(1u<<j)){attached=true;break;}
            if(!attached)buses[j].release();
        }
    }
}
// One physical speaker pair gets one copy of each event. If shared, use
// the closest listener ON THAT OUTPUT, just as BO1 does in a local game.
static int nearest(const snd_voice_t &v,unsigned mask){
    int index=-1;float best=FLT_MAX;
    for(int k=0;k<4;++k)if((mask&(1u<<k)) && g_snd.listeners[k].active){
        const auto &origin=g_snd.listeners[k].orient.origin;
        float d=0;
        for(int c=0;c<3;++c){float x=v.position[c]-origin[c];d+=x*x;}
        if(d<best){best=d;index=k;}
    }
    return index;
}
static int actorSeat(int entity){
    if(unsigned(entity)<64)for(int k=0;k<4;++k)
        if(g_snd.listeners[k].active && entity==g_snd.listeners[k].clientNum)return k;
    return -1;
}
// A voice limit belongs to the audible mix. Another output playing the
// same line must not consume this seat's sole announcer or alias slot.
bool separate(int firstEntity,int secondEntity){
    if(!activeMap || firstEntity==secondEntity)return false;
    const int a=actorSeat(firstEntity),b=actorSeat(secondEntity);
    if(a<0 || b<0)return false;
    for(int j=0;j<=4;++j){
        const unsigned group=maskAt(activeMap,j);
        if(group&(1u<<a))return !(group&(1u<<b));
    }
    return false;
}
// Local guests use the host world event pass. Select both recordings from
// the weapon definition here, when both the listeners and their buses are known.
// This scope covers the alias's secondary sounds as well as its first layer.
thread_local int shotTarget;
using NexoShots::Role;
static thread_local Role emitting;
static Role shotRole[SND_MAX_VOICES];
struct Ray {
    int playback,listener,cache;
    float ear[3],position[3],hit;
    bool pending;
};
struct Result {
    int playback,listener;
    snd_fader_t fade;
    unsigned time;
    bool valid;
};
static Ray rays[SND_MAX_VOICES][4];
static Result results[SND_MAX_VOICES][4];
void assignShot(unsigned idx){
    shotRole[idx]=emitting;
    for(auto &r:results[idx])r.valid=false;
}
// The native LOS worker owns the ray queue. No game pointers or collision
// queries escape into the XAudio2 callback. The closest ear uses BO1's ray.
void traceListeners(){
    for(auto &row:rays)for(auto &r:row)if(r.pending)
        r.hit=float(SND_LosOcclusionTrace(true,&r.cache,r.ear,r.position));
}
void resetListeners(){
    for(auto &row:rays)for(auto &r:row)r.pending=false;
    for(auto &row:results)for(auto &r:row)r.valid=false;
}
void prepareListeners(unsigned i,bool enabled){
    auto &v=g_snd.voice[i];
    unsigned need=0;
    if(enabled && (activeMap>>4) && v.alias->occlusionLevel && !(v.alias->flags&0x40) &&
       !CG_IsShowingZombieMap()){
        for(int group=0;group<=4;++group){
            const unsigned mask=maskAt(activeMap,group);
            if(!mask || (v.splitShot<0 && (mask&(1u<<(-1-v.splitShot)))))continue;
            int ear=nearest(v,mask);
            if(ear>=0 && ear!=v.closestListenerIndex)need|=1u<<ear;
        }
    }
    for(unsigned k=0;k<4;k++){
        auto &r=rays[i][k];auto &out=results[i][k];
        if(!(need&(1u<<k))){out.valid=false;r.pending=false;continue;}
        const auto &listener=g_snd.listeners[k];
        if(r.pending && r.playback==v.firstPlaybackId && r.listener==listener.clientNum){
            if(!out.valid || out.playback!=r.playback || out.listener!=r.listener){
                out.fade.value=r.hit;out.valid=true;
                out.playback=r.playback;out.listener=r.listener;
            }
            SND_FaderSetGoal(&out.fade,r.hit);
            SND_FaderSetRate(&out.fade,snd_occlusion_rate->current.value);
            const unsigned dt=unsigned(g_snd.time)-out.time;
            SND_FaderUpdate(&out.fade,.001f*float(dt>100?100:dt));
            out.time=g_snd.time;
        }else{r.cache=0;out.valid=false;}
        r.playback=v.firstPlaybackId;r.listener=listener.clientNum;
        Vec3Copy(listener.orient.origin,r.ear);Vec3Copy(v.position,r.position);
        r.pending=true;
    }
}
static void setEar(snd_voice_t &v,int idx,int ear){
    if(!snd_losOcclusion->current.enabled || !v.alias->occlusionLevel){
        v.losOcclusion.value=0.f;return;
    }
    if(idx<0 || ear==v.closestListenerIndex || !(v.alias->flags&2) || (v.alias->flags&0x40))return;
    auto &out=results[idx][ear];
    if(!out.valid || out.playback!=v.firstPlaybackId || out.listener!=g_snd.listeners[ear].clientNum){
        // Match SND_SetVoiceStartInfo's first block rather than borrowing
        // the shooter's unobstructed ray until the next worker cycle.
        int cache=0;
        const float hit=CG_IsShowingZombieMap()?0.f:float(SND_LosOcclusionTrace(false,&cache,
                          g_snd.listeners[ear].orient.origin,v.position));
        out.valid=true;out.listener=g_snd.listeners[ear].clientNum;
        out.playback=v.firstPlaybackId;out.fade.value=hit;out.time=g_snd.time;
    }
    v.losOcclusion.value=out.fade.value;
}

bool playShot(const snd_play_context &event){
    const int k=actorSeat(event.entHandle.field.entIndex);
    if(!activeMap || k<0){
        const Role saved=emitting;
        emitting=event.playerShot && event.alias==event.playerShot &&
            (event.alias!=event.worldShot || k>=0)?Role::local:Role::world;
        float pos[3]={event.position[0],event.position[1],event.position[2]};
        SNDL_Play(event.alias,event.fadeTimeMs,event.attenuation,event.entHandle,pos,
                  event.direction,event.notify!=0,event.playback);
        emitting=saved;
        return true;
    }
    bool remote=false;
    for(int j=0;j<=4;++j){
        const auto group=maskAt(activeMap,j);
        if(group && !(group&(1u<<k)))remote=true;
    }
    auto start=[&](unsigned id,int target){
        const int saved=shotTarget;
        const Role previous=emitting;
        emitting=target<0?Role::world:target>=5?Role::shared:Role::local;
        shotTarget=target;
        float pos[3]={event.position[0],event.position[1],event.position[2]};
        const int result=SNDL_Play(id,0,event.attenuation,event.entHandle,pos,event.direction,false,nullptr);
        shotTarget=saved;
        emitting=previous;
        return result;
    };
    const unsigned first=event.playerShot && SND_FindAliasFromId(event.playerShot)?event.playerShot:event.alias;
    const unsigned world=event.worldShot && SND_FindAliasFromId(event.worldShot)?event.worldShot:event.alias;
    if(first==world){
        start(first,5+k); // One source, different perspective on each destination.
    }else{
        const int own=start(first,k+1);
        if(remote || own==-1)start(world,own==-1?5+k:-k-1);
    }
    return true;
}
static int owner(const snd_voice_t &v){
    const auto &e=v.sndEnt.field;
    const auto category=SND_GroupCategory(v.group);
    if(category==SND_CATEGORY_MUSIC)return -1;
    if(v.splitShot>0 && v.splitShot<=4)return v.splitShot-1;
    if(v.splitShot)return -1;
    const int seat=actorSeat(e.entIndex);
    // Positional effects (steps, impacts, reloads, equipment) belong to the
    // world. Keep private UI, 2D weapons and character lines at their seat.
    if(seat>=0 && category==SND_CATEGORY_SFX && (v.alias->flags&2))return -1;
    if(seat>=0)return seat;
    if(v.alias->flags&2)return -1;
    if(e.localClientNum || category==SND_CATEGORY_UI)return int(e.localClientNum);
    // Non-positional music, announcements and level ambience are global.
    return -1;
}
// Distances are in map units. Some banks crossfade to a second report
// that stays near full level for thousands of units. Apply the same
// propagation law to both layers, including their sends to the room.
struct Propagation {
    float radius=0.f;
    bool body=false;
    bool tail=false;
};
static Propagation propagation(const snd_voice_t &v){
    if(v.splitShot>0 && v.splitShot<=4)return {}; // private first-person recording
    if(!v.splitShot && SND_GroupCategory(v.group)!=SND_CATEGORY_SFX)return {};
    const char *group=SND_GetGroupByIndex(v.group)->name;
    const char *name=v.alias->name;
    const bool spatial=(v.alias->flags&2)!=0;
    if(!strcmp(group,"explosion") || !strncmp(name,"exp_",4))
        return {245.f,false,strstr(name,"_dist")!=nullptr};
    if(!strcmp(group,"reload") || !strcmp(group,"shells") ||
       !strncmp(name,"wpn_melee_",10) || !strncmp(name,"wpn_grenade_bounce",18) ||
       (!strcmp(group,"foley") && (spatial || !strncmp(name,"fly_step_",9) ||
           !strncmp(name,"fly_gear",8) || !strncmp(name,"fly_cloth",9) || !strncmp(name,"fly_wpn",7))))
        return {100.f,true};
    if(v.splitShot || (spatial && !strncmp(group,"wpn_",4)))
        return {156.f,false,!strcmp(group,"wpn_dist") || strstr(name,"_dist")!=nullptr};
    if(spatial && (!strcmp(group,"projectile") || !strcmp(group,"destructable") ||
        !strcmp(group,"physics") || !strncmp(name,"wpn_",4) || actorSeat(v.sndEnt.field.entIndex)>=0))
        return {128.f};
    return {};
}
static float applyDistance(snd_voice_t &v,const Propagation &sound){
    if(!sound.radius)return 1.f;
    const float d=(std::max)(0.f,v.baseDistance-56.f)/sound.radius;
    const float distanceGain=1.f/sqrtf(1.f+d*d);
    // Keep the native crossfade, but don't let its far layer mask the
    // direct sound. Reflections fade a little more slowly than the attack.
    const float layer=sound.tail?.65f:1.f;
    v.dryLevel*=layer*distanceGain;
    v.wetLevel*=layer/sqrtf(1.f+.68f*d*d);
    if(sound.body && !(v.alias->flags&2)){
        // First-person gear recordings have no authored world cutoff.
        const float fade=(std::min)(1.f,(std::max)(0.f,(950.f-v.baseDistance)/300.f));
        v.dryLevel*=.70f*fade;
        v.wetLevel*=.45f*fade;
    }
    return 1.f/sqrtf(1.f+.16f*d*d);
}
static bool perspective(snd_voice_t &v,unsigned mask,bool stereo,int personal,
                        const Propagation &sound,float &brightness,int idx=-1){
    brightness=1.f;
    const auto *a=v.alias;
    const bool spatial=(a->flags&2)!=0;
    if(v.splitShot>=5 && (mask&(1u<<(v.splitShot-5))))personal=v.splitShot-5;
    // A flat local footstep or reload keeps its authored mix for its
    // owner. Other listeners get a point source at the action instead.
    if(!spatial && sound.radius && !v.splitShot){
        if(!sound.body || (personal>=0 && !(mask&(1u<<personal))))personal=-1;
    }
    if(!mask || (personal>=0 && !(mask&(1u<<personal))) ||
       (v.splitShot<0 && (mask&(1u<<(-v.splitShot-1))))){
        v.dryLevel=v.wetLevel=0;return false;
    }
    const auto *preset=SND_GetPanByIndex(a->pan);
    const unsigned in=v.pan.input_channel_count;
    const bool world=sound.radius && personal<0;
    if(!spatial && !world){
        if(stereo && v.pan.output_channel_count!=2){
            Snd_SpeakerMapZero(&v.pan);
            SND_PanToSpeakermap(in,2,preset,a->centerSend/65535.f,&v.pan);
        }
        return true;
    }
    if(!spatial){
        // SND_UpdateVoicePosition clears the 2D position. Its unused
        // entity offset retains the event origin for this local mix.
        Vec3Copy(v.offset,v.position);
        if(Vec3LengthSq(v.position)==0.f){
            const int actor=actorSeat(v.sndEnt.field.entIndex);
            if(actor>=0)Vec3Copy(g_snd.listeners[actor].orient.origin,v.position);
            else if(sound.body){v.dryLevel=v.wetLevel=0;return false;}
        }
    }
    const int k=personal>=0?personal:nearest(v,mask);
    if(k<0){v.dryLevel=v.wetLevel=0;return false;}
    // The native nearest-ear path can use the uncorrected mix only for
    // sounds outside the local distance model (music, dialogue, ambience).
    if(!world && personal<0 && k==v.closestListenerIndex && (!stereo || v.pan.output_channel_count==2))return true;
    const auto &ear=g_snd.listeners[k].orient;
    setEar(v,idx,k);
    v.closestListenerIndex=k;
    v.baseDistance=personal>=0?0.f:Vec3Distance(ear.origin,v.position);
    if(personal>=0){
        v.losOcclusion.value=0.f;
        for(int i=0;i<3;++i)v.position[i]=ear.origin[i]+ear.axis[0][i];
    }
    if(spatial || a->distMax>a->distMin){
        v.distanceAttenuation=float(Snd_DistanceCurveEval(SND_GetCurveByIndex(a->dryMinCurve),
            SND_GetCurveByIndex(a->dryCurve),float(a->distMin),float(a->distMax),v.baseDistance));
        v.reverbAttenuation=float(Snd_DistanceCurveEval(SND_GetCurveByIndex(a->wetMinCurve),
            SND_GetCurveByIndex(a->wetCurve),float(a->distMin),float(a->distReverbMax),v.baseDistance)*a->reverbSend/65535.f);
    }else{
        v.distanceAttenuation=1.f;
        v.reverbAttenuation=a->reverbSend/65535.f;
    }
    const unsigned channels=stereo?2:v.pan.output_channel_count;
    Snd_SpeakerMapZero(&v.pan);
    if(world || !_stricmp(preset->name,"default")){
        v.pan.input_channel_count=1;
        v.pan.output_channel_count=channels;
        const float omni=spatial?float(SND_GetOmni(&v)):0.f;
        Snd_Pan3d(Snd_GetSpeakerConfig(stereo?0:snd_speakerConfiguration->current.unsignedInt),
            v.position,ear.axis[0],ear.origin,a->centerSend/65535.f,0.f,omni,&v.pan);
        v.pan.input_channel_count=in;
        if(in==2 && (world || snd_stereo_3d->current.enabled))SND_FixupStereoPan(&v.pan);
    }else SND_PanToSpeakermap(in,channels,preset,a->centerSend/65535.f,&v.pan);
    v.dryLevel=float(SND_GetDryLevel(&v));v.wetLevel=float(SND_GetWetLevel(&v));
    if(world)brightness=applyDistance(v,sound);
    return true;
}
// Sweep real bank aliases on a copy of the mixer voice. No synthetic
// events are submitted to the game and neither camera is moved.
static void checkRange(const snd_voice_t &source){
    const int shooter=actorSeat(source.sndEnt.field.entIndex);
    if(shooter<0 || shooter>1 || !g_snd.listeners[1-shooter].active)return;
    static unsigned checked=0;
    if(checked&(1u<<shooter))return;
    checked|=1u<<shooter;
    const int listener=1-shooter;
    const auto &ear=g_snd.listeners[listener].orient;
    for(const char *name:{"wpn_colt45_fire_npc","wpn_mp5_fire_npc","wpn_grenade_explode",
        "wpn_grenade_explode_dist","fly_step_run_npc_grass","fly_step_run_plr_metal",
        "wpn_melee_whoosh_npc","wpn_assault_reload_npc_raise","prj_bullet_impact_large_concrete"}){
        auto *list=SND_FindAliasFromId(SND_HashName(name));
        if(!list || !list->head)continue;
        snd_voice_t test=source;
        test.alias=list->head;test.group=(test.alias->flags>>16)&63;
        test.splitShot=strstr(name,"_fire_")?-shooter-1:0;
        test.volModSeed=.5f;test.volModStart=1.f;
        test.losOcclusion.value=0.f;
        const auto shape=propagation(test);
        for(float d:{80.f,200.f,400.f,800.f,1600.f}){
            snd_voice_t sample=test;
            for(int i=0;i<3;++i)sample.offset[i]=sample.position[i]=ear.origin[i]+ear.axis[0][i]*d;
            float cutoff;
            const bool routed=perspective(sample,1u<<listener,true,owner(test),shape,cutoff);
            if(!routed || !shape.radius || fabsf(sample.baseDistance-d)>.1f ||
               !(sample.dryLevel>=0.f && sample.wetLevel>=0.f && cutoff>0.f && cutoff<=1.f))
                N4_TestFailure(name);
            char s[224];
            snprintf(s,sizeof s,"Range J%d %s d=%.0f dry=%.6f wet=%.6f cutoff=%.5f bankDry=%.6f bankWet=%.6f",
                listener+1,name,d,sample.dryLevel,sample.wetLevel,cutoff,
                SND_GetDryLevel(&sample),SND_GetWetLevel(&sample));
            BO1_Trace(s);
        }
    }
}
// Share the least muffled native source. Only the difference goes to an
// individual send, so a wall beside one player cannot filter all the others.
static float earFilter(IXAudio2SourceVoice *voice,IXAudio2Voice *bus,float db,float cutoff,float &previous){
    if(db<-.001f){
        // BO1 assigns 25% of its occlusion in dB to broadband attenuation,
        // and the remainder to the low-pass response referenced at 5 kHz.
        const float ratio=powf(10.f,.075f*db);
        const float freq=.64287893f*sqrtf(sqrtf(ratio/(1.f-ratio)));
        cutoff=(std::min)(cutoff,freq);
    }
    if(fabsf(previous-cutoff)>.001f || (cutoff>=1.f && previous!=1.f)){
        XAUDIO2_FILTER_PARAMETERS filter={LowPassFilter,cutoff,1.f+.4142f*(1.f-cutoff)};
        if(SUCCEEDED(voice->SetOutputFilterParameters(bus,&filter,0)))previous=cutoff;
        else if(testing())BO1_Trace("FAIL ear output filter");
    }
    return db<-.001f?powf(10.f,.0125f*db):1.f;
}
static void route(int idx,snd_voice_t *&v,snd_voice_t &primary,float &sourceDb){
    if(!activeMap && !graph[idx])return;
    auto *x=g_sd.voices[idx];
    unsigned config=0;
    for(int j=0;j<4;++j)if(maskAt(activeMap,j+1))config|=1u<<j;
    const auto sound=propagation(*v);
    // A source DSP precedes every listener. Filter the direct send on
    // each output instead, leaving first-person audio and UI untouched.
    static float lastCutoff[SND_MAX_VOICES][5][2]{};
    const bool separateLPF=(v->alias->flags&2) && !(v->alias->flags&0x40);
    if(config!=graph[idx]){
        XAUDIO2_SEND_DESCRIPTOR desc[10]{};
        unsigned n=0;
        for(auto &pair:lastCutoff[idx])pair[0]=pair[1]=1.f;
        if(config && separateLPF)desc[0].Flags=desc[1].Flags=XAUDIO2_SEND_USEFILTER;
        desc[n++].pOutputVoice=((v->alias->flags&0x3000)>>12)==2?g_sd.masterBus:g_sd.novoiceBus;
        desc[n++].pOutputVoice=g_sd.radverbBus;
        for(int j=0;j<4;++j)if(config&(1u<<j)){
            if(separateLPF)desc[n].Flags=desc[n+1].Flags=XAUDIO2_SEND_USEFILTER;
            else if(sound.radius)desc[n].Flags=XAUDIO2_SEND_USEFILTER;
            desc[n++].pOutputVoice=(v->alias->flags&0x3000)==0x2000?buses[j].master:buses[j].dry;
            desc[n++].pOutputVoice=buses[j].wet;
        }
        XAUDIO2_VOICE_SENDS sends{n,desc};
        if(FAILED(x->SetOutputVoices(&sends))){badBus.fetch_or(config);notify();return;}
        graph[idx]=config;
    }
    if(!activeMap)return;
    const int personal=owner(*v);
    primary=*v;
    float cutoff;
    const bool native=perspective(primary,activeMap&15,false,personal,sound,cutoff,idx);
    const float nativeLevel=native?float(SND_GetLpfLevel(&primary)):-1000.f;
    struct Ear { float left[2],right[2],dry,wet,db,brightness; int listener; float distance; bool audible; };
    Ear ears[4]{};
    if(separateLPF){
        float highest=nativeLevel;
        for(int j=0;j<4;j++)if(config&(1u<<j)){
            auto &ear=ears[j];
            snd_voice_t local=*v;
            ear.audible=perspective(local,maskAt(activeMap,j+1),true,personal,sound,ear.brightness,idx);
            if(!ear.audible)continue;
            ear.db=float(SND_GetLpfLevel(&local));
            highest=(std::max)(highest,ear.db);
            ear.dry=local.dryLevel;ear.wet=local.wetLevel;
            ear.listener=local.closestListenerIndex;ear.distance=local.baseDistance;
            for(unsigned c=0;c<local.pan.input_channel_count && c<2;++c){
                ear.left[c]=Snd_SpeakerMapGetVolume(&local.pan,c,0);
                ear.right[c]=Snd_SpeakerMapGetVolume(&local.pan,c,1);
            }
        }
        if(highest>=-80.f)sourceDb=highest;
        if(native && config){
            auto *dryBus=(v->alias->flags&0x3000)==0x2000?g_sd.masterBus:g_sd.novoiceBus;
            primary.dryLevel*=earFilter(x,dryBus,nativeLevel-sourceDb,1.f,lastCutoff[idx][4][0]);
            primary.wetLevel*=earFilter(x,g_sd.radverbBus,nativeLevel-sourceDb,1.f,lastCutoff[idx][4][1]);
        }
    }
    const unsigned in=v->pan.input_channel_count;
    if(!in || in>2)return;
    bool haveReference=native;
    int referenceListener=primary.closestListenerIndex;
    float referenceDry=primary.dryLevel,referenceLeft=native?Snd_SpeakerMapGetVolume(&primary.pan,0,0)*primary.dryLevel:0.f;
    if(testing() && native && primary.dryLevel>0.f)qaNative.fetch_or(activeMap&15);
    for(int j=0;j<4;++j)if(config&(1u<<j)){
        const unsigned mask=maskAt(activeMap,j+1);
        snd_voice_t local=*v;
        auto &ear=ears[j];
        const bool audible=separateLPF?ear.audible:perspective(local,mask,true,personal,sound,cutoff,idx);
        auto *direct=(v->alias->flags&0x3000)==0x2000?buses[j].master:buses[j].dry;
        float &previous=lastCutoff[idx][j][0];
        if(audible && separateLPF){
            local.closestListenerIndex=ear.listener;local.baseDistance=ear.distance;
            local.dryLevel=ear.dry*earFilter(x,direct,ear.db-sourceDb,ear.brightness,previous);
            local.wetLevel=ear.wet*earFilter(x,buses[j].wet,ear.db-sourceDb,1.f,lastCutoff[idx][j][1]);
        }else if(sound.radius && audible)
            earFilter(x,direct,0.f,cutoff,previous);
        float dry[4]{},wet[8]{};
        if(audible)for(unsigned i=0;i<in;++i){
            const float l=separateLPF?ear.left[i]:Snd_SpeakerMapGetVolume(&local.pan,i,0);
            const float r=separateLPF?ear.right[i]:Snd_SpeakerMapGetVolume(&local.pan,i,1);
            dry[i]=l*local.dryLevel;dry[in+i]=r*local.dryLevel;
            wet[i]=wet[3*in+i]=l*.70710678f*local.wetLevel;
            wet[in+i]=wet[2*in+i]=r*.70710678f*local.wetLevel;
        }
        if(FAILED(x->SetOutputMatrix(direct,in,2,dry,0)) ||
           FAILED(x->SetOutputMatrix(buses[j].wet,in,4,wet,0))){
            badBus.fetch_or(1u<<j);notify();
        }
        if(testing()){
            if(v->splitShot<0 && audible && local.dryLevel>0.f && std::getenv("NEXO_QA_RANGE"))
                checkRange(*v);
            if(audible && !strcmp(v->alias->name,"wpn_grenade_explode")){
                static int last[4]{};
                if(last[j]!=v->playbackId){
                    last[j]=v->playbackId;
                    char s[200];
                    snprintf(s,sizeof s,"Blast id=%d mask=%x distance=%.1f dry=%.5f wet=%.5f filter=%.4f",
                        v->playbackId,mask,local.baseDistance,local.dryLevel,local.wetLevel,previous);
                    BO1_Trace(s);
                }
            }
            if(v->splitShot && audible && (dry[0] || dry[in])){
                static bool seen[4][4]{};
                const int who=v->splitShot<0?-v->splitShot-1:(v->splitShot-1)%4;
                if(!seen[j][who] && strstr(v->alias->name,"fire") && !strstr(v->alias->name,"_dist")){
                    seen[j][who]=true;
                    char note[220];
                    snprintf(note,sizeof note,"Audio gun owner=%d mask=%x variant=%d distance=%.1f L=%.5f R=%.5f %s",
                        who+1,mask,v->splitShot,local.baseDistance,dry[0],dry[2*in-1],v->alias->name);
                    BO1_Trace(note);
                }
            }
            if(personal>=0 && audible!=native)qaPrivate.fetch_or(1u<<personal);
            if(audible && (v->alias->flags&2)){
                qaWorld.fetch_or(mask);
                if(!haveReference){
                    haveReference=true;referenceListener=local.closestListenerIndex;
                    referenceDry=local.dryLevel;referenceLeft=dry[0];
                }else if(local.closestListenerIndex!=referenceListener &&
                   (fabsf(local.dryLevel-referenceDry)>.00001f || fabsf(dry[0]-referenceLeft)>.00001f))
                    qaDiff.fetch_or(mask);
            }
        }
    }
    v=&primary;
}
void testUnplug(int seat){
    if(!testing())return;
    for(int j=0;j<4;++j)if(maskAt(routing.load(),j+1)&(1u<<seat)){
        BO1_Trace("Audio QA simulating endpoint loss");
        badBus.fetch_or(1u<<j);notify();return;
    }
}
bool testState(int step){
    if(!testing())return false;
    char msg[230];
    snprintf(msg,sizeof msg,"Audio QA phase=%d routing=%05x native=%x writes=%x signal=%x world=%x distinct=%x personal=%x",
        step,routing.load()&groupBits,qaNative.load(),qaWrote.load(),qaSound.load(),qaWorld.load(),qaDiff.load(),qaPrivate.load());
    BO1_Trace(msg);
    if(!step){
        const auto map=routing.load();
        if(!front.seats)return false;
        for(int j=0;j<=4;++j)if(maskAt(map,j)==((1u<<front.seats)-1))return true;
        return false;
    }
    return (qaWrote.load()&step)==unsigned(step) && (qaSound.load()&step)==unsigned(step);
}
}
