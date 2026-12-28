#pragma once
#include <algorithm>
#include <cmath>

namespace NexoMix {
// BO1's bus profiles specify linear thresholds, compression ratios, and
// attack/release times in seconds. Keep the authored 10 ms lookahead and
// both separate buses. No gain or peak stage follows the native profile.
struct BusCurve {
    float knee,power,below,attack,release;
    static float coefficient(float seconds,float hz) noexcept{
        // A zero attack means immediate response. A zero coefficient would
        // freeze the previous gain indefinitely after a loud event.
        if(!(seconds>0.f) || !std::isfinite(seconds) || !(hz>0.f))return 1.f;
        return float(-std::expm1(-5.180816459236602/(double(seconds)*hz))); // -45 dB
    }
    static float scale(float amplitude,float exponent) noexcept{
        // Never amplify by more than 12.04 dB in a profile stage.
        return (std::min)(4.f,std::pow(amplitude,exponent));
    }
    BusCurve(float hz,float threshold,float ratio,float ta,float tr) noexcept{
        const bool valid=threshold>=.02999f && threshold<=1.f && ratio>=.1f && ratio<=100.f;
        knee=valid?threshold:1.f;
        power=valid?1.f/ratio-1.f:0.f;
        below=scale(knee,power);
        attack=coefficient(ta,hz);
        release=coefficient(tr,hz);
    }
    float target(float amplitude)const noexcept{
        // Below threshold this is the constant profile makeup. Above it,
        // x * gain = x^(1/ratio). A 1:1 profile is exactly transparent.
        return amplitude<=knee || !power ? below : scale(amplitude,power);
    }
    template<class State>
    void process(State& s,float *data,unsigned count,float *meter)const noexcept{
        constexpr unsigned capacity=sizeof(s.lookahead)/sizeof(s.lookahead[0]);
        static_assert(capacity==960);
        unsigned pos=s.offset%capacity;
        if(s.gfilter==0.f && s.g==0.f && s.yfilter==0.f)s.gfilter=below;
        float minimum=4.f;
        for(unsigned i=0;i<count;++i){
            const float x=std::isfinite(data[i]) && std::fabs(data[i])<1.e10f?data[i]:0.f;
            s.lookahead[pos]=x;
            s.yfilter+=.01f*(std::fabs(x)-s.yfilter);
            s.g=target(s.yfilter);
            const float speed=s.g<s.gfilter?attack:release;
            s.gfilter+=speed*(s.g-s.gfilter);
            data[i]=s.gfilter*s.lookahead[(pos+capacity/2)%capacity];
            minimum=(std::min)(minimum,s.gfilter);
            if(++pos==capacity)pos=0;
        }
        s.offset=pos;
        if(meter)*meter=minimum;
    }
};
}
