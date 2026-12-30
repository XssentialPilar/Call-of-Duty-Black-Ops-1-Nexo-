#pragma once
#include <mutex>
#include <atomic>
#include <cstring>
#include <cstddef>

// Offline T5 DDL offsets exclude the 40 byte header. Coalesce only the bits
// changed by a validated integer leaf, keeping adjacent packed fields intact.
// A short reward touches at most two 32-byte groups in each bank. Track the
// groups in fixed storage instead of scanning both 40 KiB records under lock.
namespace LocalStats {
template<size_t Bytes> class Journal {
    static_assert(Bytes>0);
    static constexpr size_t Width=32, Groups=(Bytes+Width-1)/Width;
    struct Bank {
        unsigned char mask[Bytes]{},value[Bytes]{};
        bool marked[Groups]{};
        size_t index[Groups]{},count=0;
        void stage(size_t offset,unsigned bits,const unsigned char *src){
            const size_t end=offset+bits;
            for(size_t k=offset/8;k<=(end-1)/8;++k){
                const size_t group=k/Width;
                if(!marked[group]){
                    marked[group]=true;
                    index[count++]=group;
                }
                const unsigned lo=k==offset/8?unsigned(offset%8):0;
                const unsigned hi=k==(end-1)/8?unsigned((end-1)%8)+1:8;
                const unsigned char m=static_cast<unsigned char>((1u<<hi)-(1u<<lo));
                mask[k]|=m;
                value[k]=(value[k]&~m)|(src[k]&m);
            }
        }
        void apply(unsigned char *dst){
            while(count){
                const size_t group=index[--count];
                marked[group]=false;
                const size_t start=group*Width;
                const size_t end=start+Width<Bytes?start+Width:Bytes;
                for(size_t k=start;k<end;++k)if(mask[k]){
                    dst[k]=(dst[k]&~mask[k])|(value[k]&mask[k]);
                    mask[k]=0;
                }
            }
        }
    } bank[2];
    std::atomic<bool> dirty{false};
    std::mutex guard;
    static bool valid(size_t offset,unsigned bits,const unsigned char *src){
        return src && bits && bits<=32 && offset<=Bytes*8 && bits<=Bytes*8-offset;
    }
public:
    bool pending() const{return dirty.load();}
    bool push(bool global,size_t offset,unsigned bits,const unsigned char *src){
        if(!valid(offset,bits,src))return false;
        std::lock_guard<std::mutex> lock(guard);
        bank[global].stage(offset,bits,src);
        dirty=true;return true;
    }
    // The consumer must never observe only half of a mirrored reward.
    bool pushBoth(size_t offset,unsigned bits,const unsigned char *src){
        if(!valid(offset,bits,src))return false;
        std::lock_guard<std::mutex> lock(guard);
        bank[0].stage(offset,bits,src);
        bank[1].stage(offset,bits,src);
        dirty=true;return true;
    }
    bool apply(unsigned char *normal,unsigned char *global){
        if(!normal || !global || !dirty.load())return false;
        std::lock_guard<std::mutex> lock(guard);
        if(!dirty)return false;
        bank[0].apply(normal);
        bank[1].apply(global);
        dirty=false;return true;
    }
};
}
