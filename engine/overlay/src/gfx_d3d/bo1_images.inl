#ifdef BO1_LOCAL_MODULES
#include <win32/bo1_local.h>
#include <zlib/zlib.h>
#include <qcommon/unzip.h>
#include <mutex>
#include <atomic>
#include "bo1_effects.h"
extern bool BO1_LowTextureRoom();
#include <string>
#include <cstdio>
namespace {
// These counters are per module. Shared assets are never replicated for
// individual cameras. PreLoad is advisory and only issued by the render thread.
struct ImageMetrics {
    std::atomic<unsigned> warm[bo1fx::Count]{};
    std::atomic<unsigned> reads{}, hits{}, prefixes{};
    std::atomic<unsigned long long> skipped{};
} imageMetrics;
void warmEffect(GfxImage *image) {
    if(!image || image->streaming || image->mapType!=3 || !image->texture.map ||
       image->loadedSize<=0 || image->loadedSize>524288 || !Sys_IsRenderThread() ||
       Sys_IsDatabaseReady() || BO1_LowTextureRoom())return;
    const auto kind=bo1fx::effect(image->name);
    if(!kind)return;
    D3DSURFACE_DESC desc{};
    auto *texture=image->texture.map;
    if(FAILED(texture->GetLevelDesc(0,&desc)) || desc.Pool!=D3DPOOL_MANAGED)return;
    // Per load phase, cap driver hints even on custom maps. Do not retain
    // texture pointers, create a copy or synchronize the GPU after the hint.
    static unsigned bytes=0;
    static DWORD last=0;
    const DWORD now=GetTickCount();
    if(now-last>1000)bytes=0;
    last=now;
    if(bytes+image->loadedSize>12*1024*1024)return;
    bytes+=image->loadedSize;
    texture->PreLoad();
    ++imageMetrics.warm[kind];
}
struct ImageStore {
    struct Slot { DWORD magic,crc,size,offset; };
    Slot slots[4096]{};
    unsigned count=0, end=sizeof(slots), hits=0,writes=0,bad=0;
    static constexpr unsigned regular=96*1024*1024;
    static constexpr unsigned limit=regular+12*1024*1024; // FX reserve
    std::mutex guard;
    FILE *fp=nullptr;
    ImageStore() {
        auto path=std::string(BO1_Home())+
#ifdef KISAK_SP
            "\\CacheIWD\\story.iwi-cache";
#else
            "\\CacheIWD\\multi.iwi-cache";
#endif
        fp=fopen(path.c_str(),"r+b");
        if(!fp) {
            if(errno==ENOENT) fp=fopen(path.c_str(),"w+b");
            return;
        }
        if(fseek(fp,0,SEEK_END)) return;
        const long length=ftell(fp);
        rewind(fp);
        if(length<long(sizeof(slots)) || length>long(limit) || fread(slots,sizeof slots,1,fp)!=1) return;
        for(const auto& r:slots) {
            if(r.magic!=0x31495749 || r.offset!=end || !r.size || r.size>unsigned(length)-end) break;
            end+=r.size;
            ++count;
        }
    }
    ~ImageStore() { if(fp) fclose(fp); }
};
ImageStore& imageStore() { static ImageStore s; return s; }
}
void BO1_ImageStats() {
    auto& s=imageStore();
    std::lock_guard<std::mutex> lock(s.guard);
    char msg[128];
    sprintf_s(msg,"IWI records=%u hits=%u writes=%u invalid=%u bytes=%u",s.count,s.hits,s.writes,s.bad,s.end);
    BO1_Trace(msg);
    auto &m=imageMetrics;
    sprintf_s(msg,"FX blast=%u blood=%u impact=%u particles=%u cached=%u/%u",
        m.warm[bo1fx::Blast].load(),m.warm[bo1fx::Blood].load(),m.warm[bo1fx::Impact].load(),
        m.warm[bo1fx::Particles].load(),m.hits.load(),m.reads.load());
    BO1_Trace(msg);
    sprintf_s(msg,"IWI prefixes=%u bytesSkipped=%llu",m.prefixes.load(),m.skipped.load());
    BO1_Trace(msg);
}
#endif
static int Image_ReadPayload(unsigned char *dst,int bytes,int handle,const GfxImageFileHeader& header,const char *name) {
#ifdef BO1_LOCAL_MODULES
    // Only complete IWD entries. Check against the CRC from the currently
    // open archive, not one supplied by the cache. Preserve the FS fallback.
    const bool fx=bo1fx::effect(name)!=bo1fx::Other;
    if(BO1_Local() && handle>0 && handle<int(_countof(fsh)) && fsh[handle].zipFile &&
       bytes>=(fx?4096:16384) && bytes<=4194304 && dst) {
        auto z=reinterpret_cast<unz_s*>(fsh[handle].handleFiles.file.z);
        const DWORD size=DWORD(bytes);
        if(z && z->cur_file_info.compression_method==8 && z->cur_file_info.uncompressed_size==size+48) {
            if(fx)++imageMetrics.reads;
            const DWORD key=z->cur_file_info.crc;
            const auto valid=[&] {
                return crc32(crc32(0,reinterpret_cast<const Bytef*>(&header),48),dst,size)==key;
            };
            auto& s=imageStore();
            unsigned offset=0;
            {
                std::unique_lock<std::mutex> lock(s.guard,std::try_to_lock);
                if(lock && s.fp) {
                    for(unsigned i=0;i<s.count;++i) {
                        const auto &r=s.slots[i];
                        if(r.crc!=key || r.size!=size) continue;
                        offset=r.offset;
                        if(!fseek(s.fp,offset,SEEK_SET) && fread(dst,size,1,s.fp)==1 && valid()) {
                            ++s.hits;
                            if(fx)++imageMetrics.hits;
                            return bytes;
                        }
                        ++s.bad;
                        clearerr(s.fp);
                        break;
                    }
                } else {
                    if(lock) lock.unlock();
                    return FS_Read(dst,bytes,handle);
                }
            }
            int got=FS_Read(dst,bytes,handle);
            if(got==bytes) {
                std::unique_lock<std::mutex> lock(s.guard,std::try_to_lock);
                const unsigned ceiling=fx?ImageStore::limit:ImageStore::regular;
                if(!lock || (!offset && (s.count>=_countof(s.slots) || s.end>=ceiling || size>ceiling-s.end))) return got;
                if(!valid()) return got;
                const auto at=offset ? offset : s.end;
                if(!fseek(s.fp,at,SEEK_SET) && fwrite(dst,size,1,s.fp)==1 && !fflush(s.fp)) {
                    if(!offset) {
                        ImageStore::Slot r={0x31495749,key,size,at};
                        if(fseek(s.fp,s.count*sizeof r,SEEK_SET) || fwrite(&r,sizeof r,1,s.fp)!=1 || fflush(s.fp)) return got;
                        s.slots[s.count++]=r;
                        s.end+=size;
                    }
                    ++s.writes;
                }
            }
            return got;
        }
    }
#endif
    return FS_Read(dst,bytes,handle);
}
