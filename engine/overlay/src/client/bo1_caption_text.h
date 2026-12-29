#pragma once
#include <universal/dvar.h>
namespace bo1captions {
// Only called on localized dialogue. Keep punctuation, unlabelled lines,
// timestamps and regular gameplay/HUD messages intact.
inline const char *withoutSpeaker(const char *s) {
    if(!s)return s;
    const char *p=s;
    bool colored=false,lower=false;
    int letters=0;
    for(;*p && p-s<120;++p) {
        unsigned char c=*p;
        if(c=='^' && p[1]>='0' && p[1]<='9') {colored=true;++p;continue;}
        if(c==':') {
            if(letters<2 || (!colored && lower))return s;
            const char *after=p+1;
            if(*after!=' ' && *after!='^' && *after!='\t')return s;
            while(*after==' ' || *after=='\t')++after;
            if(*after=='^' && after[1]=='7') after+=2;
            while(*after==' ' || *after=='\t')++after;
            return *after?after:s;
        }
        if(c>='a' && c<='z')lower=true;
        if((c>='A' && c<='Z') || (c>='a' && c<='z') || c>=128)++letters;
        else if(c!=' ' && c!='.' && c!='-' && c!='\'' && c!='(' && c!=')' && !(c>='0' && c<='9')) return s;
    }
    return s;
}
inline const char *display(const char *text){
    const auto *captions=Dvar_FindVar("cg_subtitles");
    if(captions && !captions->current.enabled) return nullptr;
    const auto *names=Dvar_FindVar("cg_subtitleNames");
    return names && !names->current.enabled?withoutSpeaker(text):text;
}
}
