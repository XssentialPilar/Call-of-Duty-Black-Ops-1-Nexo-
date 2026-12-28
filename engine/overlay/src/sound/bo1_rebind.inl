// The main thread calls this only after the previous SND_Frame worker
// finished. Engine callbacks publish a flag and never tear down voices.
#ifdef KISAK_BINK_FFMPEG
std::mutex& SND_CinematicDeviceMutex();
void SND_ResumeCinematicVoice();
#endif
namespace NexoEndpoint {
struct Candidate {
    IXAudio2 *engine{};
    IXAudio2MasteringVoice *master{};
    int index=0;
#ifndef XAUDIO2_DLL
    XAUDIO2_DEVICE_DETAILS details{};
#endif
    ~Candidate(){
        if(master)master->DestroyVoice();
        if(engine)engine->Release();
    }
    bool open(const Sample &s){
        if(FAILED(XAudio2Create(&engine,0,XAUDIO2_ANY_PROCESSOR)) || !engine)return false;
#ifndef XAUDIO2_DLL
        // Ordinals change on unplug. Never apply the previous instance's
        // ordinal to the new engine, even if the channel count is identical.
        UINT32 count=0;
        if(FAILED(engine->GetDeviceCount(&count)))return false;
        bool found=false;
        for(UINT32 i=0;i<count;++i){
            if(SUCCEEDED(engine->GetDeviceDetails(i,&details)) &&
               PlayerAudio::equalEndpoint(s.id,details.DeviceID)){
                index=int(i);found=true;break;
            }
        }
        if(!found)return false;
#endif
        const unsigned options[][2]={{0,0},{0,48000},{2,48000}};
        for(const auto &choice:options){
#ifdef XAUDIO2_DLL
            HRESULT hr=engine->CreateMasteringVoice(&master,choice[0],choice[1],0,s.id.c_str(),
                                                     nullptr,AudioCategory_GameEffects);
#else
            HRESULT hr=engine->CreateMasteringVoice(&master,choice[0],choice[1],0,index,nullptr);
#endif
            if(FAILED(hr) || !master){master=nullptr;continue;}
            XAUDIO2_VOICE_DETAILS result{};
            master->GetVoiceDetails(&result);
            if(result.InputChannels && result.InputChannels<=NexoOutput::MaxChannels)return true;
            master->DestroyVoice();master=nullptr;
        }
        return false;
    }
    void install(const Sample &s){
        g_sd.xa2=engine;engine=nullptr;
        g_sd.masterVoice=master;master=nullptr;
        g_sd.deviceIndex=index;
        g_sd.deviceGUID={};g_sd.deviceGUIDValid=0;
#ifndef XAUDIO2_DLL
        g_sd.details=details;
        char guid[256]{};
        g_sd.deviceGUIDValid=SD_XAudio2GetDeviceGUID(g_sd.details.DeviceID,&g_sd.deviceGUID,guid,sizeof guid);
#endif
        PlayerAudio::nativeId=s.id;
        R_CinematicInitSound(&g_sd.deviceGUID);
    }
};

static bool resumeVoice(unsigned slot){
    auto &v=g_snd.voice[slot];
    if(!v.alias || !v.alias->soundFile)return false;
    const bool stream=SND_IsStream(slot);
    const auto *asset=stream?Snd_StreamGetHeader(slot):
        (v.alias->soundFile->u.loadSnd?&v.alias->soundFile->u.loadSnd->sound:nullptr);
    if(!asset)return false;
    const unsigned queued=stream?g_sd.streamVoices[slot].bufferQueuedCount:0;
    auto saved=positions[slot];
    if(!iSND_CreateVoiceAt(slot,asset,v.alias->flags&1,(v.alias->flags&0x3000)>>12,saved.last))
        return false;
    if(!stream)return true;
    // Retain the decoder and the two owned stream windows. DestroyVoice
    // completed all old callbacks. A released window has a null data pointer.
    auto &sv=g_sd.streamVoices[slot];
    sv.bufferQueuedCount=queued;
    positions[slot]=saved;
    const unsigned unit=framesPerBlock(asset);
    bool first=true;
    for(unsigned k=0;k<2;++k){
        const unsigned i=(queued+k)%2;
        auto buffer=sv.buffers[i];
        if(!buffer.pAudioData)continue;
        const unsigned frames=windowFrames(asset,buffer.AudioBytes);
        if(!frames)return false;
        const auto passed=saved.last>saved.window[i]?saved.last-saved.window[i]:0;
        buffer.PlayBegin=first?offset(passed,frames,false,unit):0;
        if(buffer.PlayBegin>=frames){iSND_ReleaseStreamBuffer(slot,i);continue;}
        if(first)positions[slot].base=saved.window[i]+buffer.PlayBegin;
        if(FAILED(g_sd.voices[slot]->SubmitSourceBuffer(&buffer,nullptr)))return false;
        first=false;
    }
    if(first)positions[slot].base=saved.submitted;
    return true;
}

static void release(bool *resume,bool fault){
    if(!g_sd.xa2)return;
    monitor.detach(g_sd.xa2);
    g_sd.xa2->StopEngine();
    for(unsigned i=0;i<SND_MAX_VOICES;++i)if(auto *v=g_sd.voices[i]){
        if(!fault){
            XAUDIO2_VOICE_STATE current{};
            v->GetState(&current);
            positions[i].last=positions[i].base+current.SamplesPlayed;
        }
        resume[i]=!SND_IsVoiceFree(i);
        v->DestroyVoice();g_sd.voices[i]=nullptr;
    }
#ifdef KISAK_BINK_FFMPEG
    SND_ShutdownCinematicVoice();
#endif
    // Halt the split-screen worker before changing its endpoint ID.
    PlayerAudio::shutdown();
    SD_ReleaseOutputs();
    SD_XAudio2Done();
}
static void offline(){
    for(unsigned i=0;i<SND_MAX_VOICES;++i)if(!SND_IsVoiceFree(i))SND_StopVoice(i);
    g_snd.init=0;
    monitor.installed={};
}
static void retry(){
    if(!monitor.retry.failures)BO1_Trace("Windows audio target unavailable. Retrying.");
    monitor.retry.fail(GetTickCount());
    monitor.retrying=true;
}
} // namespace NexoEndpoint

bool SD_OutputPending(){
    return NexoEndpoint::monitor.pending();
}
bool SD_StopOutputMonitor(){
    if(!NexoEndpoint::monitor.armed)return false;
    NexoEndpoint::monitor.stop();return true;
}
void SD_ServiceOutput(){
    using namespace NexoEndpoint;
    monitor.consume();
    const bool fault=monitor.critical.exchange(false,std::memory_order_acq_rel);
    const auto &target=monitor.target;
    if(!fault && g_sd.xa2 && target.mix.available() &&
       PlayerAudio::equalEndpoint(PlayerAudio::nativeId,target.id) &&
       (!monitor.installed.mix.available() || monitor.installed.sameGraph(target))){
        monitor.installed=target;
        monitor.retrying=false;monitor.retry.reset();
        return;
    }
    if(!fault && !monitor.retry.due(GetTickCount()))return;
    Candidate next;
    const bool prepared=target.mix.available() && next.open(target);
    if(!prepared && !fault){retry();return;}

#ifdef KISAK_BINK_FFMPEG
    std::lock_guard<std::mutex> movie(SND_CinematicDeviceMutex());
#endif
    bool resume[SND_MAX_VOICES]{};
    release(resume,fault);
    if(!prepared){offline();retry();return;}
    next.install(target);
    monitor.watch(g_sd.xa2);
    // SD_TryOutput adopts the preflighted master. Rebuild effects and
    // destinations before reconnecting any source to the new channel mask.
    SND_InitMasterVoice();
    if(!g_sd.masterVoice || !g_sd.masterBus || !g_sd.novoiceBus || !g_sd.radverbBus){
        SD_XAudio2Done();offline();retry();return;
    }
    g_snd.init=1;
    for(unsigned i=0;i<SND_MAX_VOICES;++i)if(resume[i] && !resumeVoice(i))SND_StopVoice(i);
    // Newly created sources start on their next ordinary SD_UpdateVoice,
    // after sends, split-player routes, pause state and capture are ready.
#ifdef KISAK_BINK_FFMPEG
    SND_ResumeCinematicVoice();
#endif
    monitor.installed=target;
    monitor.retry.reset();monitor.retrying=false;
    BO1_Trace("Windows audio endpoint restored.");
}
