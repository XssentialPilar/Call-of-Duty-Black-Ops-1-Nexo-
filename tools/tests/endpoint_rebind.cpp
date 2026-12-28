// Compile the production handoff against a fake backend. This never opens a
// device. Ensure failure to prepare a destination preserves a healthy graph.
#include <cassert>
#include <cstdint>
#include <atomic>
#include <mutex>
#include <string>
#include "../../engine/overlay/src/sound/bo1_endpoint.h"
#define SND_MAX_VOICES 3
#define KISAK_BINK_FFMPEG
using UINT32=unsigned;
using HRESULT=int;
constexpr bool FAILED(int h){return h<0;}
constexpr bool SUCCEEDED(int h){return h>=0;}
constexpr unsigned XAUDIO2_ANY_PROCESSOR=0;
static std::uint32_t ticks;
static unsigned GetTickCount(){return ticks;}
struct XAUDIO2_DEVICE_DETAILS {std::wstring DeviceID;};
struct XAUDIO2_VOICE_DETAILS {unsigned InputChannels;};
struct XAUDIO2_VOICE_STATE {unsigned SamplesPlayed;};
struct Buffer {const char *pAudioData;unsigned AudioBytes,PlayBegin;};
static int opened,masters,restored,detached,restarted,cinematicStop,cinematicResume;
static bool busy,failGraph;
static unsigned exact;
struct IXAudio2MasteringVoice {
    IXAudio2MasteringVoice(){++masters;}
    void DestroyVoice(){--masters;delete this;}
    void GetVoiceDetails(XAUDIO2_VOICE_DETAILS *d){d->InputChannels=6;}
};
struct IXAudio2 {
    IXAudio2(){++opened;}
    void Release(){--opened;delete this;}
    void StopEngine(){}
    int GetDeviceCount(UINT32* n){*n=2;return 0;}
    int GetDeviceDetails(unsigned i,XAUDIO2_DEVICE_DETAILS*d){
        d->DeviceID=i==0?L"A":L"B";return 0;
    }
    int CreateMasteringVoice(IXAudio2MasteringVoice** m,unsigned,unsigned,int,int i,void*){
        if(busy)return -1;
        exact=i;*m=new IXAudio2MasteringVoice;return 0;
    }
};
int XAudio2Create(IXAudio2** e,int,unsigned){*e=new IXAudio2;return 0;}

namespace NexoOutput {constexpr unsigned MaxChannels=24;}
namespace PlayerAudio {
std::wstring nativeId;
bool equalEndpoint(const std::wstring &a,const std::wstring &b){return a==b;}
void shutdown(){++detached;}
}
namespace NexoEndpoint {
struct Sample {
    std::wstring id;
    Format mix;
    bool sameGraph(const Sample& other)const{return id==other.id && mix==other.mix;}
};
struct Position {std::uint64_t base,last,submitted,window[2];} positions[SND_MAX_VOICES]{};
struct {
    Sample installed,target;
    Retry retry;
    bool retrying{},armed{true};
    std::atomic<bool> critical{};
    void detach(IXAudio2*){}
    void watch(IXAudio2*){}
    void stop(){armed=false;}
    void consume(){}
    bool pending()const{return armed;}
} monitor;
}
struct Source {
    unsigned played{},n{},starts[2]{};
    void GetState(XAUDIO2_VOICE_STATE *s){s->SamplesPlayed=played;}
    void DestroyVoice(){delete this;}
    int SubmitSourceBuffer(Buffer* b,void*){
        assert(n<2);starts[n++]=b->PlayBegin;return 0;
    }
};
struct Asset {};
struct Loaded {Asset sound;};
struct File {struct {Loaded *loadSnd;} u;};
struct Alias {File *soundFile;unsigned flags;};
static struct {
    struct {Alias *alias;} voice[SND_MAX_VOICES];
    int init;
} g_snd{};
static struct {
    IXAudio2 *xa2;
    IXAudio2MasteringVoice *masterVoice;
    int deviceIndex,deviceGUID,deviceGUIDValid;
    XAUDIO2_DEVICE_DETAILS details;
    struct {unsigned bufferQueuedCount;Buffer buffers[2];} streamVoices[SND_MAX_VOICES];
    Source *voices[SND_MAX_VOICES];
    bool masterBus,novoiceBus,radverbBus;
} g_sd{};
bool SND_IsStream(unsigned i){return i==0;}
static Asset streamedAsset;
const Asset *Snd_StreamGetHeader(unsigned){return &streamedAsset;}
unsigned framesPerBlock(const Asset*){return 1;}
unsigned windowFrames(const Asset*,unsigned bytes){return bytes/2;}
void iSND_ReleaseStreamBuffer(unsigned s,unsigned i){g_sd.streamVoices[s].buffers[i]={};}
int iSND_CreateVoiceAt(unsigned s,const Asset*,unsigned,unsigned,std::uint64_t played){
    ++restored;g_sd.voices[s]=new Source;g_sd.voices[s]->played=unsigned(played);return 1;
}
void SND_StopVoice(unsigned i){g_snd.voice[i].alias=nullptr;}
bool SND_IsVoiceFree(unsigned i){return !g_snd.voice[i].alias;}
std::mutex& SND_CinematicDeviceMutex(){static std::mutex guard;return guard;}
void SND_ShutdownCinematicVoice(){++cinematicStop;}
void SND_ResumeCinematicVoice(){++cinematicResume;}
void SD_ReleaseOutputs(){
    if(g_sd.masterVoice)g_sd.masterVoice->DestroyVoice();
    g_sd.masterVoice=nullptr;g_sd.masterBus=g_sd.novoiceBus=g_sd.radverbBus=false;
}
void SD_XAudio2Done(){if(g_sd.xa2)g_sd.xa2->Release();g_sd.xa2=nullptr;}
void SND_InitMasterVoice(){
    ++restarted;
    if(failGraph)SD_ReleaseOutputs();
    else g_sd.masterBus=g_sd.novoiceBus=g_sd.radverbBus=true;
}
void BO1_Trace(const char*){}
void R_CinematicInitSound(int*){}
int SD_XAudio2GetDeviceGUID(const std::wstring&,int*,char*,unsigned){return 1;}

#include "../../engine/overlay/src/sound/bo1_rebind.inl"
int main(){
    using namespace NexoEndpoint;
    assert(SD_OutputPending());
    monitor.target={L"A",{2,48000}};
    SD_ServiceOutput();
    assert(g_snd.init && opened==1 && masters==1 && restarted==1 && exact==0);
    SD_ServiceOutput();
    assert(restarted==1); // Identical observation.
    Loaded loaded{};
    File f{{&loaded}};
    Alias alias{&f,1};
    for(unsigned i=0;i<2;++i){
        g_snd.voice[i].alias=&alias;
        g_sd.voices[i]=new Source;
        g_sd.voices[i]->played=177;
    }
    g_sd.streamVoices[0]={3,{{"second",240,0},{"first",240,0}}};
    positions[0]={0,0,360,{240,120}};
    monitor.target={L"B",{6,48000}};
    busy=true;SD_ServiceOutput();
    assert(monitor.retrying && !detached && !restored && masters==1 && opened==1);
    busy=false;ticks=249;SD_ServiceOutput();
    assert(!restored && !detached && restarted==1);
    ticks=250;SD_ServiceOutput();
    assert(!monitor.retrying && exact==1 && detached==1 && restored==2);
    assert(opened==1 && masters==1 && cinematicStop==1 && cinematicResume==2);
    assert(g_sd.voices[0]->n==2 && g_sd.voices[0]->starts[0]==57);
    assert(!g_sd.voices[0]->starts[1] && g_sd.voices[1]->played==177);
    monitor.target.mix.rate=96000;
    SD_ServiceOutput();assert(restarted==3 && opened==1 && masters==1);
    monitor.target={};monitor.critical=true;SD_ServiceOutput();
    assert(!g_snd.init && !opened && !masters && monitor.retrying && SND_IsVoiceFree(0));
    monitor.target={L"B",{6,48000}};ticks+=250;
    failGraph=true;SD_ServiceOutput();
    assert(!g_snd.init && !opened && !masters && monitor.retrying);
    failGraph=false;ticks+=500;SD_ServiceOutput();
    assert(!monitor.retrying && g_snd.init && masters==1 && opened==1);
    assert(SD_StopOutputMonitor() && !SD_OutputPending() && !SD_StopOutputMonitor());
    SD_ReleaseOutputs();SD_XAudio2Done();
    assert(!opened && !masters);
}
