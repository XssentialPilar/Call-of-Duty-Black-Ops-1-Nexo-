#pragma once
#include <cstring>

// A single material pass and a single device. The first row borrows stable
// material storage. Only copy if there is another contiguous changed row.
// Never bridge a skipped register, a duplicate or the end of the pass.
namespace bo1dx {
class PixelRows {
    static constexpr unsigned capacity=16;
    alignas(16) float block[capacity*4];
    const float *first;
    unsigned base=0, count=0;
public:
    template<class Send> void flush(Send &send){
        if(!count)return;
        send(base,count==1?first:block,count);
        count=0;
    }
    template<class Send> void append(unsigned dest,const float *data,Send &send){
        if(count && (count==capacity || dest!=base+count))flush(send);
        if(!count){base=dest;first=data;}
        else {
            if(count==1)std::memcpy(block,first,4*sizeof(float));
            std::memcpy(block+4*count,data,4*sizeof(float));
        }
        ++count;
    }
};
}
