#pragma once
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <type_traits>
#include <algorithm>

namespace spatial24 {
using Word32=std::uint32_t;
constexpr unsigned MaxVoices=256, MaxPins=128, Quantum=256, Slots=8, Rate=48000;
enum Bus:Word32 { WORLD_3D, DIALOGUE_CENTER, UI_2D, MUSIC_2D, LFE_DIRECT };
struct AED { float az,el,metres; }; // positive LEFT, up, range
struct Meta {
    Word32 id, channels, bus, fallback, format, sourceHz;
    AED aed;
    float gain[2],lfe[2],front[4],spread,minDist,maxDist,occlusion;
    float world[3],origin[3],forward[3],right[3],up[3];
};
inline bool direction(AED& out,float front,float left,float up) noexcept {
    const float h=std::sqrt(front*front+left*left), r=std::sqrt(h*h+up*up);
    if(!(r>1.e-5f) || !std::isfinite(r))return false;
    out={std::atan2(left,front)*57.29577951f,std::atan2(up,h)*57.29577951f,.0254f*r};
    return true;
}
inline void fromMatrix(Meta& m,const float *a,unsigned width) noexcept {
    constexpr float angles[]={30,-30,0,0,135,-135,90,-90};
    float f=0,l=0;
    for(unsigned i=0;i<width;++i){
        const float angle=.01745329252f*(width==6&&i>3?(i==4?110.f:-110.f):angles[i]);
        for(unsigned j=0;j<m.channels;++j){
            const float v=a[i*m.channels+j];
            if(i==3){m.lfe[j]=v;continue;}
            if(i<2)m.front[i*2+j]=v;
            m.gain[j]+=v*v;
            f+=std::cos(angle)*v*v;l+=std::sin(angle)*v*v;
        }
    }
    for(unsigned j=0;j<m.channels;++j)m.gain[j]=std::sqrt(m.gain[j]);
    m.fallback=1;
    m.aed={std::atan2(l,f)*57.29577951f,0,0};
}
// Fully resolved coefficients from the active game bank. Queue the profile
// with the PCM it belongs to, including changes during device handoff.
struct NativeStage {
    float enabled,pre,post,knee,ratio,attack,release;
};
struct NativeProfile {
    float gain=1.f;
    Word32 bands{};
    float band[4][5]{};
    NativeStage effects{},main{};
};
static_assert(sizeof(NativeProfile)==144);
struct alignas(64) Packet {
    Word32 frames, count, serial;
    NativeProfile profile;
    std::uint8_t direct[MaxVoices]{};
    Meta voice[MaxVoices];
    alignas(64) float pcm[MaxVoices][2][Quantum];
};
static_assert(std::atomic<Word32>::is_always_lock_free && sizeof(std::atomic<Word32>)==4);
struct alignas(64) Ring {
    static constexpr Word32 version=0x53444007u;
    Word32 abi,bytes;
    alignas(64) std::atomic<Word32> head;
    std::atomic<Word32> overruns,close,suspended;
    alignas(64) std::atomic<Word32> tail;
    std::atomic<Word32> heartbeat,online,outputPins,underruns,latency;
    Packet data[Slots];
    void init() noexcept {
        abi=version;bytes=sizeof(Ring);
        head=tail=overruns=close=suspended=heartbeat=online=outputPins=underruns=latency=0;
    }
    Packet* write() noexcept {
        const Word32 h=head.load(std::memory_order_relaxed);
        if(h-tail.load(std::memory_order_acquire)>=Slots)return nullptr;
        return data+(h&(Slots-1));
    }
    void publish() noexcept {head.store(head.load(std::memory_order_relaxed)+1,std::memory_order_release);}
    const Packet* read() const noexcept {
        const Word32 t=tail.load(std::memory_order_relaxed);
        if(t==head.load(std::memory_order_acquire))return nullptr;
        return data+(t&(Slots-1));
    }
    void release() noexcept {tail.store(tail.load(std::memory_order_relaxed)+1,std::memory_order_release);}
};
static_assert(std::is_standard_layout_v<Packet> && std::is_standard_layout_v<Ring>);
static_assert(sizeof(Meta)==144);
static_assert(offsetof(Ring,data)==192);
// Publication of controls is independent of the XAudio2 processing thread.
// The third slot is exclusively owned by either the writer or the reader.
template<class T> class Latest {
    T storage[3]{};
    unsigned front=0,back=2;
    std::atomic<unsigned> middle{1};
public:
    void send(const T& t) noexcept {
        storage[back]=t;
        back=middle.exchange(back|4u,std::memory_order_acq_rel)&3u;
    }
    const T& get() noexcept {
        if(middle.load(std::memory_order_acquire)&4u)
            front=middle.exchange(front,std::memory_order_acq_rel)&3u;
        return storage[front];
    }
};
}
