// All mutation lives on the serialized streaming frontend or the world
// lifetime boundary. The database retains ownership of GPU and CPU assets.
#include <cstdio>
#include <cmath>
#include <atomic>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <database/db_registry.h>
#include "bo1_stream_memory.h"
void BO1_EnumLevelImages(void (*visit)(XAssetHeader,const char *,void *),void *ctx);
namespace ZoneHistory {
constexpr unsigned columns=512;
constexpr unsigned capacity=STREAM_IMAGES;
constexpr unsigned preloadCount=4096,preloadBytes=unsigned(bo1memory::ceiling);
// Only publish plain counts across the renderer / CL_InitCGame boundary.
static std::atomic<unsigned> outstanding{},readyCount{};
static unsigned loadingBudget(){
    if(BO1_LowTextureRoom())return 0;
    const long long cap=InterlockedCompareExchange(
        reinterpret_cast<volatile LONG*>(&streamFrontendGlob.mainBufferSize),0,0);
    const long long room=cap-(std::max)(Image_TrackBytes,0);
    MEMORYSTATUSEX mem{sizeof(mem)};
    if(room<=0 || !GlobalMemoryStatusEx(&mem))return 0;
    return bo1memory::initialRoom(room,mem.ullAvailVirtual,mem.ullAvailPhys,mem.ullAvailPageFile);
}
struct Hot { unsigned key,heat; };
struct Map { unsigned version,world; Hot entry[columns]; };
struct Pose { float xyz[3]; long long tick; };
struct Seed { unsigned id,key,size,rank; };
struct Session {
    Map data;
    char file[MAX_PATH];
    unsigned char used[STREAM_IMAGES];
    Seed seed[capacity];
    unsigned seedCount,seeded,queued,observations,hints,turn;
    unsigned warm,warmBytes,modelRefs,budget,zoneExtra;
    unsigned long long requested;
    unsigned warmIndices[preloadCount],readyAtFirstView;
    unsigned marked[STREAM_IMAGE_WORDS];
    bool loading,firstViewChecked;
    long long next;
    Pose pose[4];
};
static Session s;
static unsigned identity(const char *name) {
    unsigned h=2166136261u;
    if(name)while(*name)h=(h^static_cast<unsigned char>(*name++))*16777619u;
    return h?h:1;
}
// Cold loads have no observations. Count references from this world's BSP
// materials, ignoring water unions, non-pool textures and generated maps.
// Only use the counts for selection; gameplay counters start from zero.
static void countSurfaces(){
    const auto *world=rgp.world;
    if(!world || !world->dpvs.surfaces || world->surfaceCount<=0 || world->surfaceCount>65536)return;
    const auto pool=reinterpret_cast<std::uintptr_t>(DB_GetImageAtIndex(0));
    constexpr auto stride=sizeof(*DB_GetImageAtIndex(0));
    auto visit=[&](const Material *mat){
        if(!mat || !mat->textureTable)return;
        for(int j=0;j<mat->textureCount;++j){
            const auto &tex=mat->textureTable[j];
            if(tex.semantic==11 || !tex.u.image)continue;
            const auto offset=reinterpret_cast<std::uintptr_t>(tex.u.image)-pool;
            if(offset>=stride*STREAM_IMAGES || offset%stride)continue;
            auto &count=s.used[offset/stride];
            if(count<255)++count;
        }
    };
    for(int i=0;i<world->surfaceCount;++i)visit(world->dpvs.surfaces[i].material);
    // BSP terrain does not include model materials. Traverse the linked map
    // instances once for the whole session, including every LOD surface.
    if(!world->dpvs.smodelDrawInsts || unsigned(world->dpvs.smodelCount)>65536u)return;
    for(unsigned i=0;i<unsigned(world->dpvs.smodelCount);++i){
        const auto *m=world->dpvs.smodelDrawInsts[i].model;
        if(!m || !m->materialHandles)continue;
        ++s.modelRefs;
        for(unsigned j=0;j<m->numsurfs;++j)visit(m->materialHandles[j]);
    }
}
static bool eligible(const GfxImage &img){
    return img.streaming && img.streaming!=3 && img.skippedMipLevels && img.name && *img.name &&
           img.baseSize && img.baseSize<=8*1024*1024;
}
static bool better(const Seed &a,const Seed &b){
    if(a.rank!=b.rank)return a.rank>b.rank;
    if(a.size!=b.size)return a.size<b.size;
    return a.id<b.id;
}
// The engine passes maps/mp/name.d3dbsp to the renderer but the
// database owns the images under name. Match the basename exactly.
struct Owner {
    const char *name;
    size_t length;
    explicit Owner(const char *map):name(map){
        for(auto *p=map;*p;++p)if(*p=='/' || *p=='\\')name=p+1;
        length=std::strcspn(name,".");
    }
    bool matches(const char *zone)const{
        return zone && length && length<64 && !_strnicmp(name,zone,length) && !zone[length];
    }
};
static void restore(XAssetHeader h,const char *zone,void *ctx){
    const auto *img=h.image;
    if(!img || !eligible(*img))return;
    const unsigned id=DB_GetImageIndex(img);
    if(id>=STREAM_IMAGES)return;
    const unsigned key=identity(img->name);
    const auto &entry=s.data.entry[key%columns];
    const unsigned hits=entry.key==key && entry.heat>=2 ? entry.heat : 0;
    if(!hits && !s.used[id]){
        // Dynamic models, decals and effects can be linked to the level
        // without any static world surface. Keep them below touched BSP
        // materials. Do not collect unrelated frontend or shared packs.
        if(!static_cast<const Owner*>(ctx)->matches(zone))return;
        ++s.zoneExtra;
    }
    const Seed next={id,key,img->baseSize,hits*256u+s.used[id]};
    if(s.seedCount<capacity)s.seed[s.seedCount++]=next;
}
static void clearMarks(){
    for(unsigned w=0;w<STREAM_IMAGE_WORDS;++w){
        streamFrontendGlob.imageInitialBits[w]&=~s.marked[w];
        s.marked[w]=0;
    }
}
static void finish(){
    if(!s.data.version)return;
    if(s.observations && s.file[0]){
        char tmp[MAX_PATH+32];
        sprintf_s(tmp,"%s.%lu.tmp",s.file,GetCurrentProcessId());
        if(auto *fp=fopen(tmp,"wb")){
            bool ok=fwrite(&s.data,sizeof s.data,1,fp)==1;
            if(fclose(fp)!=0 || !ok || !MoveFileExA(tmp,s.file,MOVEFILE_REPLACE_EXISTING))
                DeleteFileA(tmp);
        }
    }
    char msg[416];sprintf_s(msg,"zone %08x observations=%u forecast=%u restored=%u queued=%u preloadHints=%u hintBytes=%u firstView=%u readyHints=%u models=%u budgetBytes=%u zoneExtra=%u requestedBytes=%llu",
        s.data.world,s.observations,s.hints,s.seedCount,s.queued,s.warm,s.warmBytes,unsigned(s.firstViewChecked),s.readyAtFirstView,s.modelRefs,s.budget,s.zoneExtra,s.requested);
    BO1_Trace(msg);
    clearMarks();
    outstanding.store(0,std::memory_order_release);
    std::memset(&s,0,sizeof s);
}
static void readHistory(){
    if(!BO1_Home() || !*BO1_Home())return;
    char dir[MAX_PATH];
    const int len=snprintf(dir,sizeof dir,"%s\\CacheZonas",BO1_Home());
    if(len<0 || len>=MAX_PATH-20)return;
    CreateDirectoryA(dir,nullptr);
    sprintf_s(s.file,"%s\\%08x.bin",dir,s.data.world);
    if(auto *fp=fopen(s.file,"rb")){
        Map loaded{};
        bool ok=fread(&loaded,sizeof loaded,1,fp)==1 && fgetc(fp)==EOF && !ferror(fp) &&
            loaded.version==s.data.version && loaded.world==s.data.world;
        fclose(fp);
        if(ok){
            for(auto &v:loaded.entry)if(v.heat>255)return;
            s.data=loaded;
        }
    }
}
static void begin(const char *map,unsigned checksum){
    finish();
    if(!map || !*map || strstr(map,"menu") || strstr(map,"frontend"))return;
    s.data.version=0x4e5a0001u;
    s.data.world=identity(map)^checksum;
    readHistory();
    countSurfaces();
    Owner owner(map);
    BO1_EnumLevelImages(restore,&owner);
    std::memset(s.used,0,sizeof s.used);
    std::sort(s.seed,s.seed+s.seedCount,better);
    s.loading=true;
    for(unsigned i=0;i<s.seedCount;++i)s.requested+=s.seed[i].size;
    s.budget=loadingBudget();
    for(unsigned i=0;i<s.seedCount && s.warm<preloadCount;++i){
        const auto &seed=s.seed[i];
        if(seed.size>s.budget-s.warmBytes)continue;
        s.warmIndices[s.warm++]=i;
        s.warmBytes+=seed.size;
    }
    readyCount.store(0,std::memory_order_release);
    outstanding.store(s.warm,std::memory_order_release);
}
static bool live(const Seed &seed){
    if(seed.id>=STREAM_IMAGES)return false;
    const auto &img=DB_GetImageAtIndex(seed.id)->entry;
    return eligible(img) && img.baseSize==seed.size && identity(img.name)==seed.key;
}
// Under the allocation lock, observe the commit, not the read or priority.
// A recycled slot, cancelled transfer or absent GPU resource is never ready.
static unsigned measure(bool mark){
    unsigned ready=0;
    for(unsigned n=0;n<s.warm;++n){
        const auto &seed=s.seed[s.warmIndices[n]];
        const unsigned id=seed.id,w=id>>5,mask=1u<<(id&31);
        if(id>=STREAM_IMAGES || (streamFrontendGlob.imageLoading[w]&mask))continue;
        const auto &img=DB_GetImageAtIndex(id)->entry;
        if(!img.name || img.baseSize!=seed.size || identity(img.name)!=seed.key)continue;
        if(streamFrontendGlob.imageUseBits[w]&mask){
            if(img.texture.basemap && !img.skippedMipLevels)++ready;
        }else if(mark && eligible(img) && !(streamFrontendGlob.imageInitialBits[w]&mask)){
            streamFrontendGlob.imageInitialBits[w]|=mask;
            s.marked[w]|=mask;
        }
    }
    return ready;
}
static void primeLoading(){
    if(!s.loading || !rgp.world || !s.warm)return;
    R_StreamAlloc_Lock();
    clearMarks();
    const bool allowed=!streamFrontendGlob.preloadCancelled &&
        !streamFrontendGlob.initialLoadAllocFailures && !BO1_LowTextureRoom();
    const unsigned ready=measure(allowed);
    readyCount.store(ready,std::memory_order_release);
    outstanding.store(allowed?s.warm-ready:0,std::memory_order_release);
    R_StreamAlloc_Unlock();
}
// Sorted snapshot after the worker fence. Sample a bounded number of actual
// visible textures, skipping forced assets, preload and retention priorities.
template<class Entry> static void observe(const Entry *list,int count){
    if(!s.data.version || !streamWindow.views)return;
    // EndQuery holds R_StreamAlloc_Lock. Measure actual completed hints
    // before scheduling the first view. Never infer residency from priority.
    if(!s.firstViewChecked){
        s.firstViewChecked=true;
        s.readyAtFirstView=measure(false);
    }
    if(streamFrontendGlob.frame&7)return;
    int sample=0;
    for(int i=0;i<count && i<384 && sample<32;++i){
        const auto &a=list[i];
        if(unsigned(a.id)>=STREAM_IMAGES || !(a.priority<=1.e18f && a.priority>.03f))continue;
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
    return id<STREAM_IMAGES && s.data.version && streamWindow.views && streamWindow.limit>1 && s.used[id]?
        .002f+.00005f*s.used[id]:0.f;
}
static void prime(){
    if(s.loading){
        s.loading=false;
        R_StreamAlloc_Lock();
        clearMarks();
        R_StreamAlloc_Unlock();
        outstanding.store(0,std::memory_order_release);
    }
    if(!s.data.version || !streamWindow.views || streamWindow.limit<2 ||
       (streamFrontendGlob.frame&3) || s.seeded>=s.seedCount)return;
    // More important than idle history, less important than a visible texture.
    const auto &seed=s.seed[s.seeded++];
    if(live(seed)){
        R_Stream_AddImagePartImportance(seed.id,.018f);
        ++s.queued;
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

// Called once for the primary client during CA_LOADING. The render thread
// still owns SCR_UpdateScreen, the worker fence and all D3D uploads.
void BO1_AwaitZoneImages(){
    using namespace ZoneHistory;
    if(!Sys_IsMainThread() || !R_IsRemoteScreenUpdateActive() || !R_StreamIsEnabled() ||
       !com_waitForStreamer->current.integer || !r_stream->current.integer ||
       r_streamFreezeState->current.enabled || BO1_LowTextureRoom())return;
    const unsigned start=unsigned(Sys_Milliseconds());
    unsigned changed=start, best=readyCount.load(std::memory_order_acquire);
    unsigned left=outstanding.load(std::memory_order_acquire);
    // At ten reads per batch the largest campaign levels can exceed the
    // small-map window despite steady progress. Scale the deadline without
    // relaxing the stalled-reader timeout, cancellation or memory checks.
    const unsigned initial=(std::min)(preloadCount,best+left);
    const bool full=com_waitForStreamer->current.integer>1;
    const unsigned hardLimit=full?16000u:12000u;
    unsigned deadline=full ? (std::clamp)(initial*8u,10000u,hardLimit)
                           : (std::clamp)(initial*6u,6500u,hardLimit);
    const unsigned readyAtStart=best, pendingAtStart=left;
    while(left && R_IsRemoteScreenUpdateActive() && R_StreamIsEnabled() && !BO1_LowTextureRoom()){
        const unsigned now=unsigned(Sys_Milliseconds());
        const auto done=readyCount.load(std::memory_order_acquire);
        if(done>best){changed=now;best=done;}
        if(now-changed>=650u || now-start>=hardLimit)break;
        if(now-start>=deadline){
            // Counts alone underestimate small maps on slower storage.
            // Permit one extension within the existing cap only if a
            // quarter of the original pending work has actually committed.
            if(done<=readyAtStart || done-readyAtStart<(pendingAtStart+3u)/4u)break;
            deadline=hardLimit;
        }
        NET_Sleep(2u);
        left=outstanding.load(std::memory_order_acquire);
    }
    char line[160];
    sprintf_s(line,"preload waitMs=%u pending=%u committed=%u",unsigned(Sys_Milliseconds())-start,
              left,readyCount.load(std::memory_order_acquire));
    BO1_Trace(line);
}
