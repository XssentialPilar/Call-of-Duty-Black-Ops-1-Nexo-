// Included after PlayerAudio. This MTA owns only Windows control interfaces,
// never a game voice. No endpoint or session volume setter is used here.
#include "bo1_endpoint.h"
namespace NexoEndpoint {
struct Sample {
    std::wstring id;
    Format mix;
    int volume=-1,muted=-1;
    bool sameGraph(const Sample& s)const {
        return mix==s.mix && !_wcsicmp(id.c_str(),s.id.c_str());
    }
};

static bool readEndpoint(IMMDeviceEnumerator *api,Sample &s){
    using PlayerAudio::drop;
    IMMDevice *device=nullptr;
    HRESULT h=api->GetDefaultAudioEndpoint(eRender,eConsole,&device);
    if(FAILED(h))h=api->GetDefaultAudioEndpoint(eRender,eMultimedia,&device);
    if(FAILED(h))return h==HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    DWORD status=0;
    if(FAILED(device->GetState(&status)) || status!=DEVICE_STATE_ACTIVE){
        drop(device);return false;
    }
    s.id=PlayerAudio::deviceId(device);
    IAudioClient *client=nullptr;
    if(SUCCEEDED(device->Activate(__uuidof(IAudioClient),CLSCTX_INPROC_SERVER,nullptr,
                                  reinterpret_cast<void**>(&client)))){
        WAVEFORMATEX *f=nullptr;
        if(SUCCEEDED(client->GetMixFormat(&f)) && f){
            s.mix={f->nChannels,f->nSamplesPerSec,0,f->wFormatTag,
                   f->wBitsPerSample,f->wBitsPerSample,f->wFormatTag};
            if(f->wFormatTag==WAVE_FORMAT_EXTENSIBLE && f->cbSize>=22){
                const auto *ext=reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(f);
                s.mix.mask=ext->dwChannelMask;s.mix.validBits=ext->Samples.wValidBitsPerSample;
                s.mix.encoding=ext->SubFormat.Data1;
            }
        }
        CoTaskMemFree(f);drop(client);
    }
    IAudioEndpointVolume *volume=nullptr;
    if(SUCCEEDED(device->Activate(__uuidof(IAudioEndpointVolume),CLSCTX_INPROC_SERVER,nullptr,
                                  reinterpret_cast<void**>(&volume)))){
        float v=0.f;BOOL mute=FALSE;
        if(SUCCEEDED(volume->GetMasterVolumeLevelScalar(&v)) && v>=0 && v<=1)
            s.volume=int(v*100.f+.5f);
        if(SUCCEEDED(volume->GetMute(&mute)))s.muted=mute?1:0;
        drop(volume);
    }
    drop(device);
    return !s.id.empty() && s.mix.available();
}

struct Monitor final:IXAudio2EngineCallback {
    HANDLE worker{},quit{};
    bool armed{},ownsCOM{},registered{};
    std::atomic<bool> dirty{},critical{};
    std::mutex guard;
    Sample published,target,installed;
    Retry retry;
    bool retrying{};
    void STDMETHODCALLTYPE OnProcessingPassStart() override {}
    void STDMETHODCALLTYPE OnProcessingPassEnd() override {}
    void STDMETHODCALLTYPE OnCriticalError(HRESULT) override {
        critical.store(true,std::memory_order_release);
    }
    void watch(IXAudio2 *engine){
        registered=engine && SUCCEEDED(engine->RegisterForCallbacks(this));
        if(!registered)BO1_Trace("XAudio failure callback unavailable, endpoint polling retained.");
    }
    void detach(IXAudio2 *engine){
        if(registered && engine)engine->UnregisterForCallbacks(this);
        registered=false;
    }
    static unsigned __stdcall run(void *arg){
        auto &self=*static_cast<Monitor*>(arg);
        if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))return 1;
        IMMDeviceEnumerator *api=nullptr;
        Sample previous;
        bool stable=false;
        DWORD delay=0;
        while(WaitForSingleObject(self.quit,delay)==WAIT_TIMEOUT){
            delay=800;
            if(!api && FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,
                 CLSCTX_INPROC_SERVER,__uuidof(IMMDeviceEnumerator),reinterpret_cast<void**>(&api))))continue;
            Sample now;
            if(!readEndpoint(api,now)){
                PlayerAudio::drop(api);stable=false;continue;
            }
            // Require two matching observations. Ignore transient enumeration
            // gaps while Bluetooth changes profiles or Windows rebuilds a mix.
            if(!stable || !previous.sameGraph(now)){
                previous=now;stable=true;delay=160;continue;
            }
            std::lock_guard<std::mutex> hold(self.guard);
            if(!self.published.sameGraph(now) || self.published.volume!=now.volume ||
               self.published.muted!=now.muted){
                self.published=now;
                self.dirty.store(true,std::memory_order_release);
            }
        }
        PlayerAudio::drop(api);CoUninitialize();return 0;
    }
    void start(){
        if(armed)return;
        ownsCOM=SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED));
        armed=true;
        quit=CreateEventW(nullptr,TRUE,FALSE,nullptr);
        if(quit)worker=reinterpret_cast<HANDLE>(_beginthreadex(nullptr,0,run,this,0,nullptr));
        if(!worker)BO1_Trace("Windows audio endpoint monitor could not start.");
    }
    void stop(){
        armed=false;
        if(worker){
            SetEvent(quit);WaitForSingleObject(worker,INFINITE);
            CloseHandle(worker);worker=nullptr;
        }
        if(quit){CloseHandle(quit);quit=nullptr;}
        published={};target={};installed={};critical=false;dirty=false;
        retry.reset();retrying=false;
    }
    void releaseCOM(){
        if(ownsCOM){CoUninitialize();ownsCOM=false;}
    }
    bool pending()const {
        return armed && (dirty.load(std::memory_order_acquire) ||
            critical.load(std::memory_order_acquire) || (retrying && retry.due(GetTickCount())));
    }
    void consume(){
        if(!dirty.exchange(false,std::memory_order_acq_rel))return;
        Sample snapshot;
        {std::lock_guard<std::mutex> hold(guard);snapshot=published;}
        const bool changed=!target.sameGraph(snapshot);
        if(changed)retry.reset();
        target=std::move(snapshot);
        // Trace format and mute state, never device IDs or hardware names.
        char msg[224];
        snprintf(msg,sizeof msg,"Windows audio channels=%u rate=%u mask=0x%08x format=%u encoding=%u bits=%u valid=%u volume=%d mute=%d",
            target.mix.channels,target.mix.rate,target.mix.mask,target.mix.tag,target.mix.encoding,
            target.mix.bits,target.mix.validBits,target.volume,target.muted);
        if(changed || PlayerAudio::testing())BO1_Trace(msg);
    }
};
static Monitor monitor;
struct Position {
    std::uint64_t base{},last{},submitted{},window[2]{};
};
static Position positions[SND_MAX_VOICES];
} // namespace NexoEndpoint
