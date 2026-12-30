// IWD directory cache. Never persist engine pointers or GPU handles.
#include <vector>
#include <string>
#include <cstdio>
#ifdef BO1_LOCAL_MODULES
extern void BO1_DisplayBootProgress();
#endif
namespace BO1Index {
struct Entry {
    DWORD pos,crc,size;
    char name[256];
};
struct Header {
    DWORD magic,count,high,low,stampHi,stampLo,offset,span,sum;
};
static DWORD digest(const void *data,size_t size) {
    DWORD x=2166136261u;
    auto b=static_cast<const unsigned char*>(data);
    for(size_t i=0;i<size;++i) x=(x^b[i])*16777619u;
    return x;
}
static unsigned hits,misses,images;
static bool get(const char *path, unsigned char *file, unsigned n,
                std::vector<Entry>& entries, unsigned& bytes) {
    if (!BO1_Local() || !file || !n || n>65535) return false;
    const auto z=reinterpret_cast<const unz_s*>(file);
    WIN32_FILE_ATTRIBUTE_DATA a{};
    if(!GetFileAttributesExA(path,GetFileExInfoStandard,&a)) return false;
    Header h={0x49445732,n,a.nFileSizeHigh,a.nFileSizeLow,a.ftLastWriteTime.dwHighDateTime,
              a.ftLastWriteTime.dwLowDateTime,z->offset_central_dir,z->size_central_dir,0};
    char part[48];
    sprintf_s(part,"\\%08lx.idx",digest(path,strlen(path)));
    std::string dir=std::string(BO1_Home())+"\\CacheIWD";
    auto dst=dir+part;
    entries.resize(n);
    const size_t len=n*sizeof(Entry);
    bool hit=false;
    if(auto f=fopen(dst.c_str(),"rb")) {
        Header saved{};
        hit=fread(&saved,sizeof saved,1,f)==1 && !memcmp(&h,&saved,sizeof h-sizeof(DWORD))
            && fread(entries.data(),len,1,f)==1 && fgetc(f)==EOF && digest(entries.data(),len)==saved.sum;
        fclose(f);
        DWORD last=0;
        if(hit) for(auto &e:entries) {
            if(e.pos<h.offset || e.pos-h.offset>=h.span || (last && e.pos<=last) ||
               !memchr(e.name,0,sizeof(e.name))) {hit=false;break;}
            last=e.pos;
        }
    }
    if(!hit) {
        if(unzGoToFirstFile(file)!=0) return false;
        for(unsigned i=0;i<n;++i) {
            Entry &e=entries[i];
            e={};
            unz_file_info_s info{};
            if(unzGetCurrentFileInfo(file,&info,e.name,sizeof(e.name),0,0,0,0)!=0 ||
               info.size_filename>=sizeof(e.name)) return false;
            unzGetCurrentFileInfoPosition(file,&e.pos);
            e.crc=info.crc;
            e.size=info.uncompressed_size;
            if(i+1<n && unzGoToNextFile(file)!=0) return false;
        }
        h.sum=digest(entries.data(),len);
        CreateDirectoryA(dir.c_str(),nullptr);
        const auto tmp=dst+"."+std::to_string(GetCurrentProcessId())+".tmp";
        if(auto f=fopen(tmp.c_str(),"wb")) {
            bool ok=fwrite(&h,sizeof h,1,f)==1 && fwrite(entries.data(),len,1,f)==1;
            if(fclose(f)!=0 || !ok || !MoveFileExA(tmp.c_str(),dst.c_str(),MOVEFILE_REPLACE_EXISTING))
                DeleteFileA(tmp.c_str());
        }
        ++misses;
    } else ++hits;
    for(auto &e:entries) {
        const auto l=strlen(e.name);
        bytes+=unsigned(l+1);
        if(l>4 && !_stricmp(e.name+l-4,".iwi")) ++images;
    }
    return true;
}
static void report() {
    char msg[110];
    sprintf_s(msg,"IWD index hits=%u built=%u images=%u",hits,misses,images);
#ifdef BO1_LOCAL_MODULES
    BO1_DisplayBootProgress();
#endif
    BO1_Trace(msg);
    hits=misses=images=0;
}
}
