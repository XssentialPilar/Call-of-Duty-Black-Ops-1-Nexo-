#pragma once
#include <zlib/zlib.h>
#include <cstddef>
#include <cstdint>
#include <vector>

// Small ASCII chunks let both MSVC and clang compile the same built-in
// compressed resources, without a DLL search path or a loose runtime file.
namespace NexoResource {
struct Block {
    const char *const *segments;
    size_t count,packed,unpacked;
};
inline bool inflate(const Block &src,std::vector<unsigned char> &out,size_t limit){
    if(!src.segments || !src.count || !src.packed || !src.unpacked ||
       src.unpacked>limit || src.packed>limit+65536)return false;
    std::vector<unsigned char> data;
    data.reserve(src.packed);
    unsigned bits=0,value=0;
    for(size_t n=0;n<src.count;++n){
        for(const char *p=src.segments[n];*p;++p){
            unsigned c=*p;
            if(c=='=')continue;
            unsigned digit=c>='A'&&c<='Z'?c-'A':c>='a'&&c<='z'?c-'a'+26:
                c>='0'&&c<='9'?c-'0'+52:c=='+'?62:c=='/'?63:64;
            if(digit>=64)return false;
            value=(value<<6)|digit;
            bits+=6;
            if(bits>=8){
                if(data.size()>=src.packed)return false;
                bits-=8;
                data.push_back(static_cast<unsigned char>(value>>bits));
            }
        }
    }
    if(data.size()!=src.packed)return false;
    out.resize(src.unpacked);
    uLongf size=static_cast<uLongf>(out.size());
    return uncompress(out.data(),&size,data.data(),static_cast<uLong>(data.size()))==Z_OK &&
           size==src.unpacked;
}
}
