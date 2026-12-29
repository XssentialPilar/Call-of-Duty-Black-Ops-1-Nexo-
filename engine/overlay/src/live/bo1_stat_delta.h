#pragma once
#include <mutex>
#include <atomic>
#include <cstring>
#include <cstddef>

// Offline T5 DDL offsets exclude the 40 byte header. Coalesce only the bits
// changed by a validated integer leaf, keeping adjacent packed fields intact.
// The server producer owns no profile pointers. The main thread consumes the
// batch immediately before the existing checksummed, redundant profile save.
namespace LocalStats {
template<size_t Bytes> class Journal {
    struct Bank { unsigned char mask[Bytes]{},value[Bytes]{}; } bank[2];
    std::atomic<bool> dirty{false};
    std::mutex guard;
public:
    bool pending() const{return dirty.load();}
    bool push(bool global, size_t offset, unsigned bits, const unsigned char *src){
        if(!src || !bits || bits>32 || offset>Bytes*8 || bits>Bytes*8-offset)return false;
        std::lock_guard<std::mutex> lock(guard);
        Bank &b=bank[global];
        for(size_t i=offset;i<offset+bits;i++){
            unsigned char bit=static_cast<unsigned char>(1u<<(i%8));
            b.mask[i/8]|=bit;
            b.value[i/8]=(b.value[i/8]&~bit)|(src[i/8]&bit);
        }
        dirty=true;return true;
    }
    bool apply(unsigned char *normal,unsigned char *global){
        std::lock_guard<std::mutex> lock(guard);
        if(!dirty || !normal || !global)return false;
        for(int i=0;i<2;i++){
            auto &b=bank[i];auto *dst=i?global:normal;
            for(size_t k=0;k<Bytes;++k)if(b.mask[k]){
                dst[k]=(dst[k]&~b.mask[k]) | (b.value[k]&b.mask[k]);
                b.mask[k]=0;
            }
        }
        dirty=false;return true;
    }
};
}
