#pragma once
#include <cstddef>
namespace bo1guest {
// Private input flags. They are never sent directly as usercmd bits.
constexpr unsigned scores = 1u << 14, toggle = 1u << 15;
constexpr unsigned first = 1u << 16, slots = first * 15;
constexpr unsigned navigation = (1u << 20) | (1u << 21);
constexpr unsigned up = 1u << 20, down = 1u << 21;
inline bool equal(const char *p, size_t len, const char *name) {
    for(size_t i=0;i<len;++i){
        char c=p[i];
        if(c>='A' && c<='Z')c+=32;
        if(!name[i] || c!=name[i])return false;
    }
    return name[len]==0;
}
inline unsigned action(const char *start, const char *end) {
    const size_t len=end-start;
    if(equal(start,len,"+scores"))return scores;
    if(equal(start,len,"togglescores"))return toggle;
    if(!equal(start,len,"+actionslot"))return 0;
    while(*end==' ' || *end=='\t')++end;
    if(*end<'1' || *end>'4')return 0;
    const unsigned n=*end++-'1';
    while(*end==' ' || *end=='\t')++end;
    return !*end || *end==';' ? first<<n : 0;
}
struct Controls {
    bool visible=false;
    unsigned pending=0;
    // Preserve a short press if two input samples share a command timestamp.
    // Consume it only on a frame the command ring will actually accept.
    unsigned update(unsigned held,unsigned pressed,bool enabled,bool live,bool newCmd) {
        if(!enabled){visible=latched=false;pending=0;return 0;}
        if(pressed&toggle)latched=!latched;
        visible=latched || (held&scores);
        if(visible || !live){pending=0;return 0;}
        pending|=pressed&slots;
        if(!newCmd)return 0;
        const unsigned emit=pending;
        pending=0;
        return emit;
    }
    bool latched=false;
};
}
