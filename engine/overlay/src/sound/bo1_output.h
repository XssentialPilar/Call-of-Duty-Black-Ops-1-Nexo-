#pragma once
#include <cmath>
#include <cstdint>

// BO1 bank pan maps have room for two inputs by eight outputs. Keep them
// intact. Expand only the final, destination-major XAudio2 send matrix.
namespace NexoOutput {
constexpr unsigned MaxChannels=24;
enum Position : unsigned char {
    FL,FR,FC,LFE,BL,BR,FLC,FRC,BC,SL,SR,TC,TFL,TFC,TFR,TBL,TBC,TBR,
    // WAVEFORMATEXTENSIBLE has no defined bits for these positions.
    LFE2,TSL,TSR,BFC,BFL,BFR,Unused
};
struct Vec { float front, right, up; };
struct Layout {
    unsigned count=0, bed=2;
    bool extended=false, uhd=false;
    Position slot[MaxChannels]{};
    Vec axis[MaxChannels]{};
    int find(Position p) const {
        for(unsigned i=0;i<count;++i)if(slot[i]==p)return int(i);
        return -1;
    }
};
inline Vec direction(Position p,bool wide){
    // Angles in the listener's local space. Positive azimuth is right.
    constexpr float az[]={-30,30,0,0,-135,135,-15,15,180,-90,90,0,-45,0,45,-135,180,135,0,-90,90,0,-45,45,0};
    const float deg=.01745329252f;
    float a=az[p];
    if(wide){
        if(p==FL || p==FR)a*=1.5f;
        if(p==FLC || p==FRC)a*=1.5f;
    }
    const float e=deg*(p==TC?90.f:((p>=TFL && p<=TBR)||p==TSL||p==TSR)?45.f:
                               (p>=BFC && p<=BFR)?-30.f:0.f);
    return {std::cos(a*deg)*std::cos(e),std::sin(a*deg)*std::cos(e),std::sin(e)};
}
inline Layout layout(unsigned channels,std::uint32_t mask){
    Layout d;
    if(!channels || channels>MaxChannels)return d;
    d.count=channels;
    for(auto &p:d.slot)p=Unused;
    unsigned n=0;
    // Windows orders channels by ascending speaker bit. Do not assign
    // invented speaker bits to reserved or vendor-specific channels.
    if(!(mask & ~0x3ffffu)){
        for(unsigned b=0;b<18;++b)if(mask&(1u<<b))d.slot[n++]=Position(b);
    }
    if(n!=channels || (channels>1 && (mask&3u)!=3u)){
        for(auto &p:d.slot)p=Unused;
        if(channels==24 && !mask){
            // UHDTV channel order, ITU-R BS.2159-1 section 8.1.1.
            constexpr Position order[]={FL,FR,FC,LFE,BL,BR,FLC,FRC,BC,LFE2,SL,SR,
                TFL,TFR,TFC,TC,TBL,TBR,TSL,TSR,TBC,BFC,BFL,BFR};
            for(unsigned i=0;i<24;++i)d.slot[i]=order[i];
            d.uhd=true;
        }else{
            if(channels==1)d.slot[0]=FC;
            else {d.slot[0]=FL;d.slot[1]=FR;}
            if(!mask){
                if(channels==3)d.slot[2]=LFE;
                if(channels==4){d.slot[2]=BL;d.slot[3]=BR;}
                if(channels==5){d.slot[2]=FC;d.slot[3]=SL;d.slot[4]=SR;}
                if(channels==7){
                    d.slot[2]=FC;d.slot[3]=LFE;d.slot[4]=SL;d.slot[5]=SR;d.slot[6]=BC;
                }
                if(channels==6 || channels==8){
                    d.slot[2]=FC;d.slot[3]=LFE;d.slot[4]=channels==8?BL:SL;d.slot[5]=channels==8?BR:SR;
                    if(channels==8){d.slot[6]=SL;d.slot[7]=SR;}
                }
            }
        }
    }
    const bool back=d.find(BL)>=0 && d.find(BR)>=0;
    const bool side=d.find(SL)>=0 && d.find(SR)>=0;
    d.bed=back && side?8u:back || side?6u:2u;
    for(unsigned i=0;i<channels;++i){
        const auto p=d.slot[i];
        d.axis[i]=direction(p,d.uhd);
        if((p>=TC && p!=Unused && p!=LFE2) || p==FLC || p==FRC || p==BC)d.extended=true;
    }
    return d;
}

// Win32 Bink drives DirectSound separately. Keep the original gain at
// normal levels and reserve headroom for simultaneous full-scale tracks.
inline int movieTrackGain(float volume,unsigned tracks){
    if(!(volume>0.f) || !std::isfinite(volume))return 0;
    const float gain=(volume>1.f?1.f:volume)*.70700002f;
    const float cap=tracks>1?.445625f:.89125f;
    return int(32768.f*(gain<cap?gain:cap));
}

inline bool bass(Position p){return p==LFE || p==LFE2;}
inline int sourceIndex(Position p,unsigned bed){
    switch(p){
    case FL:return 0;
    case FR:return 1;
    case FC:return 2;
    case LFE:case LFE2:return 3;
    case BL:return 4;
    case BR:return 5;
    case SL:return bed==8?6:4;
    case SR:return bed==8?7:5;
    default:return -1;
    }
}

// An unpositioned source stays on its authored channels. Never fan out
// stereo music, UI or speech across a surround array. LFE is an authored
// feed, not a copy of the full-range mix.
inline void route(const Layout &d,const float *bed,unsigned width,unsigned in,
                  float *dst,const Vec *relative=nullptr,float omni=0.f){
    if(!in || in>2 || !d.count || d.count>MaxChannels)return;
    for(unsigned i=0;i<d.count*in;++i)dst[i]=0.f;
    if(width!=2 && width!=6 && width!=8)return;
    const bool foldCenter=width>=6 && d.find(FC)<0;
    const bool foldRear=width>=6 && d.find(BL)<0 && d.find(SL)<0;
    const bool splitRear=width==6 && d.bed==8;
    for(unsigned i=0;i<d.count;++i){
        const auto p=d.slot[i];
        const int index=sourceIndex(p,width);
        for(unsigned j=0;j<in;++j){
            if(d.count==1){
                dst[j]=.5f*(bed[j]+bed[in+j]);
                continue;
            }
            float gain=unsigned(index)<width?bed[in*index+j]:0.f;
            if(width==8 && d.bed==6 && (p==BL || p==BR || p==SL || p==SR)){
                const unsigned first=(p==BL || p==SL)?4:5;
                gain=.70710678f*(bed[first*in+j]+bed[(first+2)*in+j]);
            }
            if((d.uhd && bass(p)) || (splitRear && (p==BL || p==BR || p==SL || p==SR)))gain*=.70710678f;
            if(p==FL || p==FR){
                if(foldCenter)gain+=.70710678f*bed[2*in+j];
                if(foldRear)gain+=.70710678f*bed[(p==FL?4:5)*in+j];
            }
            dst[i*in+j]=gain;
        }
    }
    if(!relative || !d.extended || width!=d.bed || width<6 || !(omni<1.f))return;

    // Keep BO1 distance, filtering, occlusion and diffuse contribution.
    // Pan only the directional component in 3D. Linked energy normalization
    // avoids a level jump as a source crosses the height/horizon boundary.
    const Vec v=*relative;
    const float len2=v.front*v.front+v.right*v.right+v.up*v.up;
    if(!(len2>1.e-6f) || !std::isfinite(len2))return;
    const float inv=1.f/std::sqrt(len2);
    float w[MaxChannels]{}, sum=0.f;
    for(unsigned i=0;i<d.count;++i){
        if(bass(d.slot[i]) || d.slot[i]==Unused)continue;
        const Vec a=d.axis[i];
        float dot=(v.front*a.front+v.right*a.right+v.up*a.up)*inv;
        if(dot<=0.f)continue;
        // Smooth lobes, narrow enough to localize close frontal channels.
        dot*=dot;dot*=dot;dot*=dot;
        w[i]=dot;
        sum+=dot*dot;
    }
    if(!(sum>1.e-8f))return;
    const float blend=(1.f-(omni<0.f?0.f:omni))*(sum<.01f?sum*100.f:1.f);
    for(unsigned j=0;j<in;++j){
        float power=0.f;
        for(unsigned i=0;i<d.count;++i)
            if(!bass(d.slot[i]))power+=dst[i*in+j]*dst[i*in+j];
        if(!(power>0.f))continue;
        float mixed[MaxChannels]{},after=0.f;
        const float peak=std::sqrt(power/sum);
        for(unsigned i=0;i<d.count;++i){
            if(bass(d.slot[i]))continue;
            mixed[i]=(1.f-blend)*dst[i*in+j]+blend*w[i]*peak;
            after+=mixed[i]*mixed[i];
        }
        if(!(after>0.f))continue;
        const float norm=std::sqrt(power/after);
        for(unsigned i=0;i<d.count;++i)
            if(!bass(d.slot[i]))dst[i*in+j]=mixed[i]*norm;
    }
}

inline void reverb(const Layout &d,float *dst){
    // The stock reverb is four channels (rear L, front R, rear R, front L).
    for(unsigned i=0;i<d.count*4;++i)dst[i]=0.f;
    for(unsigned i=0;i<d.count;++i){
        const Position p=d.slot[i];
        if(d.count==1){for(int k=0;k<4;++k)dst[k]=.5f;break;}
        if(p==FL)dst[4*i+3]=1.f;
        if(p==FR)dst[4*i+1]=1.f;
        if(p==BL || p==SL)dst[4*i]=d.bed==8?.70710678f:1.f;
        if(p==BR || p==SR)dst[4*i+2]=d.bed==8?.70710678f:1.f;
    }
}
}
