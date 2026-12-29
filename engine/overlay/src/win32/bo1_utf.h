#pragma once
// T5 uses raw control bytes and some native releases use DBCS. Consume only
// complete, minimal UTF-8 sequences. Invalid inputs go to the stock decoder.
namespace NexoUtf {
constexpr unsigned mark=0x10000;
inline unsigned decode(unsigned a,unsigned b,unsigned c,int &size){
    if(a<0xc2 || a>=0xf0 || (b&0xc0)!=0x80)return 0;
    if(a<0xe0){size=2;return ((a&31)<<6)|(b&63);}
    if((c&0xc0)!=0x80 || (a==0xe0 && b<0xa0) || (a==0xed && b>=0xa0))return 0;
    size=3;
    return ((a&15)<<12)|((b&63)<<6)|(c&63);
}
inline unsigned tagged(unsigned u){
    // Keep Latin-1 native when the particular T5 font contains it.
    return u<256?u:(u|mark);
}
// The low Latin-1 extension differs between regular, bold and title fonts.
// R_GetCharacterGlyph would silently turn a missing closing quote into a dot.
// Both the layout pass and the material selection must make the same choice.
template<class Font>
inline unsigned glyphKey(const Font *font,unsigned letter){
    if(letter<0xa1 || letter>0xff || !font || !font->glyphs || font->glyphCount<96)return letter;
    int first=96,end=font->glyphCount;
    while(first<end){
        const int mid=first+(end-first)/2;
        const unsigned cp=font->glyphs[mid].letter;
        if(cp==letter)return letter;
        if(cp<letter)first=mid+1;
        else end=mid;
    }
    return mark|letter;
}
inline bool wide(unsigned u) {return u>=(mark|0x3000);}
inline bool closing(unsigned cp){
    return cp==0x3001 || cp==0x3002 || cp==0xff0c || cp==0xff01 || cp==0xff1f ||
        cp==0xff09 || cp==0x300d || cp==0x300f || cp==0x3011 || cp==0xff1a || cp==0xff1b;
}
inline int encode(unsigned cp,char *out){
    cp&=0xffff;
    if(cp<0x80){out[0]=static_cast<char>(cp);return 1;}
    if(cp<0x800){
        out[0]=static_cast<char>(0xc0|(cp>>6));
        out[1]=static_cast<char>(0x80|(cp&63));
        return 2;
    }
    out[0]=static_cast<char>(0xe0|(cp>>12));
    out[1]=static_cast<char>(0x80|((cp>>6)&63));
    out[2]=static_cast<char>(0x80|(cp&63));
    return 3;
}
}
