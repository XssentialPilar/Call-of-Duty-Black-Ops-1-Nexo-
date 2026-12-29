#pragma once
#include <win32/bo1_utf.h>

namespace NexoFit {
// Two-line help captions only. Measure whole runs with the actual T5 font.
// Never split UTF-8, ASCII words/commands, or detach closing punctuation.
// The returned tail points into the original immutable language pack.
template<unsigned N,class Measure>
const char *helpLines(const char *src,char (&first)[N],int available,Measure width){
    first[0]=0;
    if(!src || !*src || available<=0)return nullptr;
    unsigned bytes=0;
    while(src[bytes]){
        if(bytes+1>=N || src[bytes]=='^' || src[bytes]=='\n')return nullptr;
        first[bytes]=src[bytes];++bytes;
    }
    first[bytes]=0;
    // Validate before measuring even the first candidate. A malformed tail
    // must never be handed to the T5 decoder as an unterminated DBCS run.
    for(unsigned pos=0;pos<bytes;){
        const auto *p=reinterpret_cast<const unsigned char*>(src+pos);
        int step=1;
        if(*p>=128 && !NexoUtf::decode(p[0],p[1],pos+2<bytes?p[2]:0,step))return nullptr;
        pos+=step;
    }
    if(width(src)<=available)return nullptr;
    int best=0;
    unsigned cut=0,start=0,prev=0;
    for(unsigned pos=0;pos<bytes;){
        const auto *p=reinterpret_cast<const unsigned char*>(src+pos);
        int step=1;
        unsigned cp=*p;
        if(cp>=128){
            cp=NexoUtf::decode(p[0],p[1],pos+2<bytes?p[2]:0,step);
            if(!cp)return nullptr;
        }
        const bool space=cp==' ';
        const auto asian=[](unsigned c){
            return (c>=0x3040 && c<=0x30ff) || (c>=0x3400 && c<=0x9fff) ||
                (c>=0xf900 && c<=0xfaff);
        };
        const bool adjacent=asian(cp) || asian(prev);
        const bool opening=prev==0x300c || prev==0x300e || prev==0xff08 ||
            prev==0x3010 || prev=='(' || prev=='[' || prev==0x201c;
        const bool closing=NexoUtf::closing(cp) || cp=='.' || cp==',' || cp==':' ||
            cp=='!' || cp=='?' || cp==')' || cp==']' || cp==0x201d || cp==0x30fc;
        if(pos && prev!=' ' && !opening && !closing && (space || adjacent)){
            unsigned next=pos;
            while(next<bytes && src[next]==' ')++next;
            if(next<bytes){
                first[pos]=0;
                const int a=width(first),b=width(src+next);
                first[pos]=src[pos];
                const int cost=a>b?a:b;
                if(a>0 && b>0 && (!cut || cost<best)){
                    best=cost;cut=pos;start=next;
                }
            }
        }
        prev=cp;
        pos+=step;
    }
    if(!cut)return nullptr;
    first[cut]=0;
    return src+start;
}
}
