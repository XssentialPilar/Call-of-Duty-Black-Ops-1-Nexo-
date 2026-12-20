// All mutation lives on the serialized streaming frontend or the world
// lifetime boundary. The database retains ownership of GPU and CPU assets.
#include <cstdio>
#include <cmath>
#include <database/db_registry.h>
namespace ZoneHistory {
constexpr unsigned columns=512;
struct Hot { unsigned key,heat; };
struct Map { unsigned version,world; Hot entry[columns]; };
struct Pose { float xyz[3]; long long tick; };
struct Session {
    Map data;
    char file[MAX_PATH];
    unsigned char used[STREAM_IMAGES];
    int seed[64];
    unsigned seedCount,seeded,observations,hints,turn;
    long long next;
    Pose pose[4];
};
static Session s;
static unsigned identity(const char *name) {
    unsigned h=2166136261u;
    if(name)while(*name)h=(h^static_cast<unsigned char>(*name++))*16777619u;
    return h?h:1;
}
static void restore(XAssetHeader h,void*){
    const auto *img=h.image;
    if(!img || !img->name || !img->streaming || img->streaming==3 || !img->skippedMipLevels ||
       img->baseSize>1536*1024 || s.seedCount>=64)return;
    unsigned key=identity(img->name);
    const auto &entry=s.data.entry[key%columns];
    if(entry.key==key && entry.heat>=2){
        const int id=DB_GetImageIndex(img);
        if(unsigned(id)<STREAM_IMAGES)s.seed[s.seedCount++]=id;
    }
}
static void finish(){
    if(!s.data.version)return;
    if(s.observations && s.file[0]){
        char tmp[MAX_PATH+32];
        sprintf_s(tmp,"%s.%lu.tmp",s.file,GetCurrentProcessId());
        if(auto *fp=fopen(tmp,"wb")){
            bool ok=fwrite(&s.data,sizeof s.data,1,fp)==1;
            if(fclose(fp)==0 && ok)MoveFileExA(tmp,s.file,MOVEFILE_REPLACE_EXISTING);
        }
    }
    char msg[160];sprintf_s(msg,"zone %08x observations=%u forecast=%u restored=%u queued=%u",
        s.data.world,s.observations,s.hints,s.seedCount,s.seeded);
    BO1_Trace(msg);
    s={};
}
static void begin(const char *map,unsigned checksum){
    finish();
    if(!map || !*map || !BO1_Home() || !*BO1_Home() || strstr(map,"menu"))return;
    s.data.version=0x4e5a0001u;
    s.data.world=identity(map)^checksum;
    char dir[MAX_PATH];
    if(snprintf(dir,sizeof dir,"%s\\CacheZonas",BO1_Home())>=MAX_PATH-20)return;
    CreateDirectoryA(dir,nullptr);
    sprintf_s(s.file,"%s\\%08x.bin",dir,s.data.world);
    if(auto *fp=fopen(s.file,"rb")){
        Map loaded{};
        bool ok=fread(&loaded,sizeof loaded,1,fp)==1 && fgetc(fp)==EOF &&
            loaded.version==s.data.version && loaded.world==s.data.world;
        fclose(fp);
        if(ok){
            for(auto &v:loaded.entry)if(v.heat>255)return;
            s.data=loaded;
            // Only match live streamable assets. Never consume indices from disk.
            DB_EnumXAssets_FastFile(ASSET_TYPE_IMAGE,restore,nullptr,false);
        }
    }
}
// Sorted snapshot after the worker fence. Sample a bounded number of actual
// visible textures, skipping forced assets, preload and retention priorities.
template<class Entry> static void observe(const Entry *list,int count){
    if(!s.data.version || !streamWindow.views || (streamFrontendGlob.frame&7))return;
    int sample=0;
    for(int i=0;i<count && i<384 && sample<32;++i){
        const auto &a=list[i];
        if(a.priority>1.e18f || a.priority<=.03f)continue;
        const auto &img=DB_GetImageAtIndex(a.id)->entry;
        if(!img.streaming || img.streaming==3 || !img.name)continue;
        ++sample;
        if(s.used[a.id]==255)continue;
        ++s.used[a.id];++s.observations;
        unsigned key=identity(img.name);
        auto &entry=s.data.entry[key%columns];
        if(entry.key==key){if(entry.heat<255)++entry.heat;}
        else if(entry.heat>1)--entry.heat;
        else entry={key,1};
    }
}
static float retention(unsigned id){
    return s.data.version && streamWindow.views && streamWindow.limit>1 && s.used[id]?
        .002f+.00005f*s.used[id]:0.f;
}
static void prime(){
    if(!s.data.version || !streamWindow.views || streamWindow.limit<2 ||
       (streamFrontendGlob.frame&3) || s.seeded>=s.seedCount)return;
    // More important than idle history, less important than a visible texture.
    int id=s.seed[s.seeded++];
    const auto &img=DB_GetImageAtIndex(id)->entry;
    if(img.streaming && img.streaming!=3 && img.skippedMipLevels && img.name){
        unsigned key=identity(img.name);
        if(s.data.entry[key%columns].key==key)R_Stream_AddImagePartImportance(id,.018f);
    }
}
static void predict(const float *pos,unsigned slot,float maxSq){
    if(!s.data.version || slot>=streamWindow.views || slot>=4 || !pos)return;
    auto &last=s.pose[slot];
    const auto now=BO1Clock::read(),freq=BO1Clock::get().hz;
    const auto dt=now-last.tick;
    if(dt<freq/30)return;
    float v[3],sq=0.f;
    for(int i=0;i<3;++i){
        v[i]=pos[i]-last.xyz[i];last.xyz[i]=pos[i];sq+=v[i]*v[i];
    }
    last.tick=now;
    if(now<s.next || dt>freq/4 || !(sq>1.f && sq<128.f*128.f) ||
       streamWindow.limit<2 || maxSq<=0.f || BO1_LowTextureRoom())return;
    if(slot!=s.turn && now-s.next<freq/12)return;
    const float speed=sqrtf(sq)*float(freq)/dt;
    if(speed<45.f || speed>600.f)return;
    StreamUpdateCmd cmd{};
    cmd.frontend=&streamFrontendGlob;
    // Roughly 400 ms of travel. This is an extra, lower-weight static query
    // only. Never move the view or replace the full per-player visibility pass.
    const float lead=(std::min)(145.f,speed*.4f)/sqrtf(sq);
    for(int i=0;i<3;++i)cmd.viewPos[i]=pos[i]+lead*v[i];
    cmd.maxDistSq=(std::min)(maxSq,520.f*520.f);
    cmd.distanceScale[0]=8.f;cmd.distanceScale[1]=4.f;
    Sys_AddWorkerCmdInternal(&r_stream_updateWorkerCmd,reinterpret_cast<unsigned char *>(&cmd),0);
    s.next=now+freq/12;s.turn=(slot+1)%streamWindow.views;++s.hints;
}
}
void BO1_ZoneOpen(const char *map,unsigned checksum){ZoneHistory::begin(map,checksum);}
void BO1_ZoneClose(){ZoneHistory::finish();}
