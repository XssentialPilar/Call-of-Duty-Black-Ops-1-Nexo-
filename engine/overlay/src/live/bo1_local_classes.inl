#include "bo1_local_classes.h"
#include <client/cl_keys.h>
#pragma push_macro("min")
#undef min
#include "custom_class_transport.h"
#pragma pop_macro("min")
#include <client/splitscreen.h>
#include <win32/native4_qa.h>
extern int N4_MenuOwner();
namespace LocalClasses {
using Store=openblops::OfflineProfileStore;
using Snapshot=openblops::OfflineProfileSnapshot;
struct Entry {
    Store store;
    Snapshot data;
    persistentStats normal{},global{};
    bool ready=false;
};
static Entry profiles[8];
static Snapshot defaults;
static unsigned offset,bits,version;
static int seats[4]{},seatCount,editing=-1;
static char savedNames[10][Snapshot::NameBytes];
static int savedSelection;

// Keep the factory CAC before the PC host profile is loaded. No guest is
// initialized from a different player's edited weapons or class names.
static void factory(const persistentStats *normal,const persistentStats *global) {
    const auto *state=LiveStats_GetCacDDLState();
    if(!normal || !global || !state || !state->ddl || !state->member ||
        state->absoluteOffset<0 || state->member->size<=0)return;
    const unsigned start=unsigned(state->absoluteOffset)+320;
    const unsigned size=unsigned(state->member->size);
    if(start>=8*STATS_BUFFER_SIZE || size>8*STATS_BUFFER_SIZE-start)return;
    offset=start;bits=size;version=state->ddl->version;
    for(int i=0;i<2;++i) {
        const auto data=customclasses::Pack((i?global:normal)->statsBuffer,offset,bits);
        memcpy(defaults.Stats(i),data.data(),data.size());
    }
    for(auto &p:profiles)p.ready=false;
}
static bool prepare(int id) {
    if(id==0)return true;
    if(unsigned(id)>=8 || !bits)return false;
    auto &p=profiles[id];
    if(p.ready)return true;
    char a[MAX_PATH],b[MAX_PATH];
    if(snprintf(a,sizeof a,"%s\\cac-p%d-a.dat",BO1_Home(),id+1)>=MAX_PATH ||
       snprintf(b,sizeof b,"%s\\cac-p%d-b.dat",BO1_Home(),id+1)>=MAX_PATH)return false;
    p.data=defaults;
    auto result=p.store.Load(a,b,version,bits,p.data,nullptr);
    if(result==Store::LoadResult::Unreadable) {
        BO1_Trace("CAC profile unreadable, preserving copies");
        return false;
    }
    const auto *normal=LiveStorage_GetPersStatsBuffer(0,STATS_LOCATION_NORMAL,true);
    const auto *global=LiveStorage_GetPersStatsBuffer(0,STATS_LOCATION_GLOBAL,true);
    if(!normal || !global)return false;
    p.normal=*normal;p.global=*global;
    customclasses::Unpack(p.normal.statsBuffer,offset,bits,p.data.Stats(0));
    customclasses::Unpack(p.global.statsBuffer,offset,bits,p.data.Stats(1));
    for(int i=0;i<10;++i) {
        p.data.Name(i)[Snapshot::NameBytes-1]=0;
        if(!*p.data.Name(i))
            I_strncpyz(p.data.Name(i),UI_SafeTranslateString(i<5 ? va("CLASS_SLOT%d_CAPS",i+1) :
                va("CLASS_PRESTIGE%d",i-4)),Snapshot::NameBytes);
    }
    p.ready=true;
    return true;
}
bool begin(int profile) {
    if(editing>=0 || !prepare(profile))return false;
    editing=profile;
    if(!profile)return true;
    savedSelection=Dvar_GetInt("ui_customclass_selected");
    Dvar_SetIntByName("ui_customclass_selected",0);
    for(int i=0;i<10;++i) {
        I_strncpyz(savedNames[i],Dvar_GetString(customClassDvars[i]),sizeof(savedNames[i]));
        Dvar_SetStringByName(customClassDvars[i],profiles[profile].data.Name(i));
    }
    LiveStorage_InitCustomClassesNames();
    return true;
}
void finish() {
    const int id=editing;
    editing=-1;
    if(id<=0)return;
    auto &p=profiles[id];
    for(int i=0;i<2;++i) {
        auto data=customclasses::Pack((i?p.global:p.normal).statsBuffer,offset,bits);
        memcpy(p.data.Stats(i),data.data(),data.size());
    }
    for(int i=0;i<10;++i) {
        I_strncpyz(p.data.Name(i),Dvar_GetString(customClassDvars[i]),Snapshot::NameBytes);
        Dvar_SetStringByName(customClassDvars[i],savedNames[i]);
    }
    Dvar_SetIntByName("ui_customclass_selected",savedSelection);
    if(!p.store.Save(p.data))BO1_Trace("CAC write failed, retained in memory");
    else if(N4_BackgroundTest()) {
        BO1_Trace("CAC saved and host restored");
        if(getenv("NEXO_QA_CAC")) {
            auto *normal=LiveStorage_GetStatsBuffer(0,STATS_LOCATION_NORMAL,true);
            auto original=customclasses::Pack(normal->statsBuffer,offset,bits);
            if(!memcmp(original.data(),p.data.Stats(0),original.size()))N4_TestFailure("CAC loadouts identical");
            auto saved=p.data;
            p.ready=false;
            if(!prepare(id) || saved.bytes!=p.data.bytes)N4_TestFailure("CAC save reload");
            BO1_Trace("CAC loadouts independent and reloaded");
        }
    }
}
void select(const int *selected,int count) {
    finish();
    seatCount=0;
    for(int k=0;k<count && k<4;++k) {
        int id=selected[k];
        if(!prepare(id))id=-1;
        seats[k]=id;
        ++seatCount;
    }
}
bool privateEditor() { return editing>0; }
static int menuProfile() {
    if(!Sys_IsMainThread())return -1;
    if(editing>=0)return editing;
    if(!seatCount || !CL_SplitScreenSessionRequested() || !Key_IsCatcherActive(0,16))return -1;
    int k=N4_MenuOwner();
    return k>=0 && k<seatCount ? seats[k] : -1;
}
const char *name(int index) {
    if(editing>=0 || unsigned(index)>=10)return nullptr; // editor owns live dvars
    int id=menuProfile();
    return id>0 && profiles[id].ready ? profiles[id].data.Name(index) : nullptr;
}
// Only redirect local UI accesses, never the actual offline account saver.
static persistentStats *view(int controller,statsLocation loc) {
    if(controller)return nullptr;
    int id=menuProfile();
    if(id<=0 || !profiles[id].ready)return nullptr;
    if(loc==STATS_LOCATION_NORMAL || loc==STATS_LOCATION_STABLE)return &profiles[id].normal;
    if(loc==STATS_LOCATION_GLOBAL || loc==STATS_LOCATION_GLOBALSTABLE)return &profiles[id].global;
    return nullptr;
}
void apply(int port,unsigned char *normal,unsigned char *global) {
    if(!bits || !CL_SplitScreenSessionRequested())return;
    for(int k=0;k<seatCount;++k) {
        if(port!=Com_LocalClient_GetNetworkID(k))continue;
        int id=seats[k];
        if(id==0)return;
        const Snapshot &data=id>0?profiles[id].data:defaults;
        customclasses::Unpack(normal,offset,bits,data.Stats(0));
        customclasses::Unpack(global,offset,bits,data.Stats(1));
        if(N4_BackgroundTest()) {
            auto check=customclasses::Pack(normal,offset,bits);
            if(memcmp(check.data(),data.Stats(0),check.size()))N4_TestFailure("local CAC assignment");
            char msg[96];
            snprintf(msg,sizeof msg,"CAC slot=%d profile=%d hash=%08x",k+1,id+1,customclasses::Hash(check.data(),check.size()));
            BO1_Trace(msg);
        }
        return;
    }
}
}
