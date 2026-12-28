#pragma once
#include "device.h"
#include <xaudio2.h>

namespace spatial24 {
namespace native_detail {

// Shared-mode system endpoint. Input samples are already binaural or speaker
// PCM. Keep the source mask explicit and let Windows convert to its mix rate.
inline DWORD mask(unsigned n)noexcept{
    switch(n){
        case 3:return 0x7;    // L R C
        case 5:return 0x37;   // L R C BL BR
        case 7:return 0x70f;  // L R C LFE BC SL SR
        default:return n<=8?output_detail::speakerMask(n):0;
    }
}
struct Stream final : IXAudio2VoiceCallback, IXAudio2EngineCallback {
    static constexpr unsigned block=480;
    output_detail::Queue audio;
    output_detail::Event ready,quit;
    IXAudio2SourceVoice *voice{};
    std::atomic<bool> online{},closing{};
    std::atomic<unsigned> latency{},beats{};
    float banks[2][block*8]{};

    void fill(float *samples)noexcept{
        if(!audio.render(block,[&](unsigned i,unsigned c,float x,unsigned){
            samples[i*audio.channels+c]=x;
        }))std::memset(samples,0,audio.channels*block*sizeof(float));
    }
    bool enqueue(float *samples)noexcept{
        XAUDIO2_BUFFER b{};
        b.AudioBytes=block*audio.channels*sizeof(float);
        b.pAudioData=reinterpret_cast<BYTE*>(samples);
        b.pContext=samples;
        return SUCCEEDED(voice->SubmitSourceBuffer(&b));
    }
    void STDMETHODCALLTYPE OnBufferEnd(void *context)override{
        if(closing.load() || audio.failed.load())return;
        auto *samples=static_cast<float*>(context);
        fill(samples);
        if(!enqueue(samples))audio.failed=true;
        else ++beats;
    }
    void STDMETHODCALLTYPE OnVoiceError(void*,HRESULT)override{audio.failed=true;}
    void STDMETHODCALLTYPE OnCriticalError(HRESULT)override{audio.failed=true;}
    void STDMETHODCALLTYPE OnBufferStart(void*)override{}
    void STDMETHODCALLTYPE OnLoopEnd(void*)override{}
    void STDMETHODCALLTYPE OnStreamEnd()override{}
    void STDMETHODCALLTYPE OnVoiceProcessingPassStart(UINT32)override{}
    void STDMETHODCALLTYPE OnVoiceProcessingPassEnd()override{}
    void STDMETHODCALLTYPE OnProcessingPassStart()override{}
    void STDMETHODCALLTYPE OnProcessingPassEnd()override{}

    void monitor(IXAudio2 *engine,UINT32 rate){
        unsigned last=0,stamp=GetTickCount();
        while(!audio.failed && WaitForSingleObject(quit.h,online?100:5)==WAIT_TIMEOUT){
            const unsigned now=GetTickCount(),tick=beats.load();
            if(last==tick){
                if(now-stamp>1200)break;
                continue;
            }
            last=tick;stamp=now;
            XAUDIO2_PERFORMANCE_DATA stats{};
            engine->GetPerformanceData(&stats);
            // The driver reports samples at the mastering rate. Also count
            // one queued bank and half the bank currently being processed.
            latency=block+block/2+unsigned(std::uint64_t(stats.CurrentLatencyInSamples)*48000u/rate);
            if(!online.exchange(true))SetEvent(ready.h);
        }
    }
    void run(){
        output_detail::Com<IXAudio2> engine;
        if(FAILED(XAudio2Create(&engine.p,0,XAUDIO2_DEFAULT_PROCESSOR)) ||
           FAILED(engine.p->RegisterForCallbacks(this)))return;
        IXAudio2MasteringVoice *master{};
        if(SUCCEEDED(engine.p->CreateMasteringVoice(&master,XAUDIO2_DEFAULT_CHANNELS,
            XAUDIO2_DEFAULT_SAMPLERATE,0,nullptr,nullptr,AudioCategory_GameEffects))){
            XAUDIO2_VOICE_DETAILS details{};
            master->GetVoiceDetails(&details);
            auto source=output_detail::wave(audio.channels,output_detail::Format::Float,mask(audio.channels));
            if(details.InputSampleRate && SUCCEEDED(engine.p->CreateSourceVoice(&voice,&source.Format,
                    XAUDIO2_VOICE_NOPITCH,1.f,this))){
                if(enqueue(banks[0]) && enqueue(banks[1]) && SUCCEEDED(voice->Start()))
                    monitor(engine.p,details.InputSampleRate);
                closing=true;online=false;
                engine.p->StopEngine();
                voice->DestroyVoice();
            }
            master->DestroyVoice();
        }
        engine.p->UnregisterForCallbacks(this);
    }
    static unsigned __stdcall worker(void *ptr){
        auto &s=*static_cast<Stream*>(ptr);
        if(SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED))){
            s.run();
            CoUninitialize();
        }
        s.online=false;s.audio.failed=true;
        SetEvent(s.ready.h);
        return 0;
    }
};
} // namespace native_detail

struct Native {
private:
    using Stream=native_detail::Stream;
    mutable std::atomic<unsigned> readers{};
    std::atomic<Stream*> live{};
    Stream *state{};
    HANDLE thread{};
    struct View {
        const Native &device;
        Stream *s;
        explicit View(const Native &d)noexcept:device(d){++d.readers;s=d.live.load();}
        ~View(){--device.readers;}
    };
public:
    Native()=default;
    Native(const Native&)=delete;
    Native& operator=(const Native&)=delete;
    ~Native(){stop();}
    bool start(unsigned channels){
        stop();
        if(!native_detail::mask(channels))return false;
        state=new(std::nothrow) Stream;
        if(!state)return false;
        state->audio.channels=channels;
        state->quit.h=CreateEventW(nullptr,TRUE,FALSE,nullptr);
        state->ready.h=CreateEventW(nullptr,TRUE,FALSE,nullptr);
        if(state->quit.h && state->ready.h)
            thread=reinterpret_cast<HANDLE>(_beginthreadex(nullptr,0,Stream::worker,state,0,nullptr));
        if(!thread || WaitForSingleObject(state->ready.h,5000)!=WAIT_OBJECT_0 ||
           !state->online || state->audio.failed){stop();return false;}
        live=state;
        return true;
    }
    bool push(const float *samples,unsigned frames)noexcept{
        View v(*this);
        return v.s && v.s->online && v.s->audio.put(samples,frames);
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
