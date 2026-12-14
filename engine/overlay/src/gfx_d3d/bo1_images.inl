#ifdef BO1_LOCAL_MODULES
#include <win32/bo1_local.h>
#include <zlib/zlib.h>
#include <qcommon/unzip.h>
#include <mutex>
#include <string>
#include <cstdio>
namespace {
struct ImageStore {
    struct Slot { DWORD magic,crc,size,offset; };
    Slot slots[4096]{};
    unsigned count=0, end=sizeof(slots), hits=0,writes=0,bad=0;
    static constexpr unsigned limit=96*1024*1024;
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
}
#endif
static int Image_ReadPayload(unsigned char *dst,int bytes,int handle,const GfxImageFileHeader& header) {
#ifdef BO1_LOCAL_MODULES
    // Only complete IWD entries. Check against the CRC from the currently
    // open archive, not one supplied by the cache. Preserve the FS fallback.
    if(BO1_Local() && handle>0 && handle<int(_countof(fsh)) && fsh[handle].zipFile &&
       bytes>=16384 && bytes<=4194304 && dst) {
        auto z=reinterpret_cast<unz_s*>(fsh[handle].handleFiles.file.z);
        const DWORD size=DWORD(bytes);
        if(z && z->cur_file_info.compression_method==8 && z->cur_file_info.uncompressed_size==size+48) {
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
                if(!lock || (!offset && (s.count>=_countof(s.slots) || size>ImageStore::limit-s.end))) return got;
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
