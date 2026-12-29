#pragma once
#include <win32/bo1_utf.h>
#include <win32/bo1_languages.h>
#include <algorithm>
namespace NexoType {
struct Metric {
    unsigned code;
    unsigned short page,x,y;
    signed char left,top;
    unsigned char width,height,advance;
};
inline constexpr Metric metrics[]={
#include "bo1_type_metrics.inc"
};
inline const Metric *find(unsigned letter){
    if(letter<NexoUtf::mark)return nullptr;
    const unsigned cp=letter&0xffff;
    unsigned region=0;
    if(cp>=0x3000){
        const int locale=LocalLanguage::current(LocalLanguage::captionFonts?
            LocalLanguage::Subtitle:LocalLanguage::Game);
        region=locale==11 || locale==13?1:locale==10?3:2;
    }
    auto get=[](unsigned key)->const Metric*{
        auto *p=std::lower_bound(std::begin(metrics),std::end(metrics),key,
            [](const Metric &m,unsigned k){return m.code<k;});
        return p!=std::end(metrics) && p->code==key?p:nullptr;
    };
    if(auto *p=get(cp+(region<<16)))return p;
    // Subtitle and UI languages may legitimately differ.
    if(region)for(unsigned i=1;i<=3;++i)if(i!=region)
        if(auto *p=get(cp+(i<<16)))return p;
    return nullptr;
}
// T5's condensed faces have a zero (bold: negative) trailing
// bearing on capital I. The previous glyph can also touch the stem
// after raster snapping. Return matching ink and advance metrics to
// *all* callers, without changing asset memory or texture coordinates.
inline const Glyph *spacing(const Font_s *font,const Glyph *source,unsigned letter){
    switch(letter&0xffffu){
    case 'I':case 0xcc:case 0xcd:case 0xce:case 0xcf:case 0x130:
    case 0x406:case 0x407:break;
    default:return source;
    }
    if(!font || !source || !font->glyphs || font->glyphCount<96 || source->dx>240 ||
       source->x0>120 || font->glyphs['I'-32].dx==font->glyphs['W'-32].dx)return source;
    const int height=font->glyphs['H'-32].pixelHeight;
    // Skip wide display and monospaced console fonts. The adjustment
    // follows the cap height, so measuring at a lower scale is still exact.
    if(height<12 || font->glyphs['I'-32].dx*5>=height*2)return source;
    const int start=(std::clamp)((height+8)/16,1,4);
    const int trailing=int(source->dx)-int(source->x0)-int(source->pixelWidth);
    const int end=(std::clamp)(1-trailing,0,2);
    static thread_local Glyph adjusted[32]{};
    static thread_local unsigned slot=0;
    auto &g=adjusted[slot++&31];
    g=*source;
    g.x0=char(g.x0+start);
    g.dx=static_cast<unsigned char>(g.dx+start+end);
    return &g;
}
inline const Glyph *scaled(Font_s *font,unsigned letter){
    const Metric *m=find(letter);
    if(!m || !font || !font->glyphs || font->glyphCount<96)return nullptr;
    // R_GetCharacterGlyph borrows a glyph through the next few calls.
    // Width and paint queries can run on separate threads and share no state.
    static thread_local Glyph slots[32]{};
    static thread_local unsigned cursor=0;
    auto &g=slots[(cursor++)&31];
    const auto &cap=font->glyphs['H'-32];
    const float ratio=(std::clamp)(cap.pixelHeight/27.f,.15f,3.f);
    auto round=[](float x){return int(x>=0?x+.5f:x-.5f);};
    g.letter=(unsigned short)letter;
    g.x0=(char)round(m->left*ratio);
    g.y0=(char)(cap.y0+round((27+m->top)*ratio));
    g.pixelWidth=(unsigned char)(std::max)(1,round(m->width*ratio));
    g.pixelHeight=(unsigned char)(std::max)(1,round(m->height*ratio));
    g.dx=(unsigned char)(std::max)(1,round(m->advance*ratio));
    g.s0=m->x/1024.f;g.t0=m->y/1024.f;
    g.s1=(m->x+m->width)/1024.f;g.t1=(m->y+m->height)/1024.f;
    return &g;
}
}
