#pragma once
// Centered BO1 menu coordinates. Fit art, prompts and mouse targets together.
namespace NexoFit {
inline float factor(float width,float height,float sx,float sy){
    if(width<=0 || height<=0 || sx<=0 || sy<=0)return 1.f;
    const float x=width/(676.f*sx),y=height/(464.f*sy);
    const float fit=x<y?x:y;
    return fit<1.f?fit:1.f;
}
template<typename Placement> inline Placement canvas(Placement p){
    const float scale=factor(p.realViewportSize[0],p.realViewportSize[1],
                            p.scaleVirtualToReal[0],p.scaleVirtualToReal[1]);
    for(int axis=0;axis<2;axis++){
        p.scaleVirtualToReal[axis]*=scale;
        p.scaleRealToVirtual[axis]/=scale;
    }
    return p;
}
}
