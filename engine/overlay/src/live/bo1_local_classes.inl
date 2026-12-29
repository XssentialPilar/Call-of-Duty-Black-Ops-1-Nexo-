#include "bo1_local_classes.h"
#include <bgame/bg_weapons_attachment.h>
#include <client/cl_rank.h>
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
static persistentStats starter;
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
    starter=*normal;
    for(int i=0;i<2;++i) {
        const auto data=customclasses::Pack((i?global:normal)->statsBuffer,offset,bits);
        memcpy(defaults.Stats(i),data.data(),data.size());
    }
    for(auto &p:profiles)p.ready=false;
}
// Classes belong to a guest. The progression account belongs to this PC.
static bool refresh(Entry &p){
    const auto *normal=LiveStorage_GetPersStatsBuffer(0,STATS_LOCATION_NORMAL,true);
    const auto *global=LiveStorage_GetPersStatsBuffer(0,STATS_LOCATION_GLOBAL,true);
    if(!normal || !global)return false;
    p.normal=*normal;p.global=*global;
    customclasses::Unpack(p.normal.statsBuffer,offset,bits,p.data.Stats(0));
    customclasses::Unpack(p.global.statsBuffer,offset,bits,p.data.Stats(1));
    return true;
}
static bool prepare(int id) {
    if(id==0)return true;
    if(unsigned(id)>=8 || !bits)return false;
    auto &p=profiles[id];
    if(p.ready)return refresh(p);
    char a[MAX_PATH],b[MAX_PATH];
    if(snprintf(a,sizeof a,"%s\\cac-p%d-a.dat",BO1_Home(),id+1)>=MAX_PATH ||
       snprintf(b,sizeof b,"%s\\cac-p%d-b.dat",BO1_Home(),id+1)>=MAX_PATH)return false;
    p.data=defaults;
    auto result=p.store.Load(a,b,version,bits,p.data,nullptr);
    if(result==Store::LoadResult::Unreadable) {
        BO1_Trace("CAC profile unreadable, preserving copies");
        return false;
    }
    if(!refresh(p))return false;
    for(int i=0;i<10;++i) {
        p.data.Name(i)[Snapshot::NameBytes-1]=0;
        if(!*p.data.Name(i))
            I_strncpyz(p.data.Name(i),UI_SafeTranslateString(i<5 ? va("CLASS_SLOT%d_CAPS",i+1) :
                va("CLASS_PRESTIGE%d",i-4)),Snapshot::NameBytes);
    }
    p.ready=true;
    return true;
}
// Only the wallet and purchase records are shared during a guest edit.
// Never merge a stale copy over a profile which has changed meanwhile.
static persistentStats opening;
static void sharePurchases(Entry &p){
    if(BG_UnlockablesHasFullAccess())return;
    auto *account=LiveStorage_GetPersStatsBuffer(0,STATS_LOCATION_NORMAL,true);
    const auto *root=LiveStats_GetRootDDLState();
    ddlState_t cp{};
    if(!account || !root || !DDL_MoveTo(root,&cp,2,"PlayerStatsList","CODPOINTS"))return;
    auto *owner=reinterpret_cast<char*>(account->statsBuffer);
    auto *guest=reinterpret_cast<char*>(p.normal.statsBuffer);
    auto *start=reinterpret_cast<char*>(opening.statsBuffer);
    if(DDL_GetInt(&cp,guest)==DDL_GetInt(&cp,start))return;
    ddlState_t fields[3]={cp};
    if(!DDL_MoveTo(root,&fields[1],1,"itemStats") || !DDL_MoveTo(root,&fields[2],1,"weaponStats"))return;
    for(auto &f:fields){
        if(!f.member || f.absoluteOffset<0 || f.member->size<=0)return;
        const unsigned first=320u+unsigned(f.absoluteOffset),length=unsigned(f.member->size);
        if(first>=8*STATS_BUFFER_SIZE || length>8*STATS_BUFFER_SIZE-first ||
           (first<offset+bits && offset<first+length))return;
        if(customclasses::Pack(account->statsBuffer,first,length)!=
           customclasses::Pack(opening.statsBuffer,first,length))return;
    }
    persistentStats next=*account;
    for(auto &f:fields){
        const unsigned first=320u+unsigned(f.absoluteOffset),length=unsigned(f.member->size);
        auto field=customclasses::Pack(p.normal.statsBuffer,first,length);
        customclasses::Unpack(next.statsBuffer,first,length,field.data());
    }
    if(DDL_GetInt(&cp,reinterpret_cast<char*>(next.statsBuffer))==DDL_GetInt(&cp,guest))
        memcpy(owner,next.statsBuffer,STATS_BUFFER_SIZE);
}
bool begin(int profile) {
    if(editing>=0 || !prepare(profile))return false;
    editing=profile;
    if(!profile)return true;
    opening=profiles[profile].normal;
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
    sharePurchases(p);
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
// Use the same fallback in class tiles and the 3D character. Never edit
// the saved design while reading a menu expression.
int preview(int controller,const char *name,const ddlState_t &field,int current){
    if(controller || !bits || !name || current<=0 || BG_UnlockablesHasFullAccess() ||
       !LiveStorage_OfflineStatsReady(0) || field.absoluteOffset<0 || !field.member)return current;
    const unsigned start=320u+unsigned(field.absoluteOffset);
    if(start<offset || start>=offset+bits || unsigned(field.member->size)>offset+bits-start)return current;
    const int slot=BG_UnlockablesGetLoadoutSlotFromString(name);
    if(slot<0 || slot>=39 || slot==34 || (slot<24 && slot%12))return current;
    const int stock=DDL_GetInt(&field,reinterpret_cast<char*>(starter.statsBuffer));
    if(stock==current)return current;
    const int item=slot==33?BG_UnlockablesGetFaceCamoItemIndex(current):current;
    return BG_UnlockablesIsItemValidNotNull(item) && BG_UnlockablesIsItemPurchased(0,item)?current:stock;
}
// Validate a disposable copy at spawn / network send. Keeping original
// designs on disk lets a player earn an item later without losing a class.
void filter(unsigned char *normal,unsigned char *global){
    if(BG_UnlockablesHasFullAccess() || !bits || !normal || !global)return;
    auto *cac=LiveStats_GetCacDDLState();
    auto *root=LiveStats_GetRootDDLState();
    ddlState_t xp{},prestige{};
    if(!cac || !root || !DDL_MoveTo(root,&xp,2,"PlayerStatsList","RANKXP") ||
       !DDL_MoveTo(root,&prestige,2,"PlayerStatsList","PLEVEL"))return;
    const int rank=CL_GetRankForXp(DDL_GetInt(&xp,reinterpret_cast<char*>(global)));
    const int level=DDL_GetInt(&prestige,reinterpret_cast<char*>(normal));
    auto permitted=[&](int item){
        return BG_UnlockablesIsItemValidNotNull(item) &&
            !BG_UnlockablesIsItemLockedForRank(level,rank,item) &&
            BG_UnlockablesIsItemPurchasedFromBuffer(normal,item);
    };
    char *factoryData=reinterpret_cast<char*>(starter.statsBuffer);
    unsigned changed=0;
    for(int c=0;c<=CUSTOM_CLASS_COUNT;++c){
        const bool shared=c==CUSTOM_CLASS_COUNT;
        const auto *name=shared?nullptr:BG_UnlockablesGetCustomClassName(customClass_t(c));
        int weapon=0;
        bool resetWeapon=false;
        for(int j=shared?35:0;j<(shared?39:35);++j){
            const auto *slot=BG_UnlockablesGetLoadoutSlotName(loadoutSlot_t(j));
            ddlState_t field{};
            if(!slot || !(shared ? DDL_MoveTo(cac,&field,1,slot) :
                           DDL_MoveTo(cac,&field,2,name,slot)))continue;
            const int current=DDL_GetInt(&field,reinterpret_cast<char*>(normal));
            const int stock=DDL_GetInt(&field,factoryData);
            const int part=j%12;
            int replacement=current;
            if(j<24 && part==0){
                weapon=current;
                resetWeapon=current!=stock && !permitted(current);
                if(resetWeapon)replacement=stock;
            }else if(j<24){
                if(resetWeapon)replacement=stock;
                else if(current>0){
                    if(!BG_UnlockablesIsItemValidNotNull(weapon))replacement=0;
                    else if(part<=5){
                        if(!SV_CACValidate_IsItemAttachmentPurchased(normal,weapon,current,level,rank))
                            replacement=0;
                    }else if(part<=10){
                        const eWeaponOptionGroup groups[]={WEAPONOPTION_GROUP_RETICLE,
                            WEAPONOPTION_GROUP_RETICLE_COLOR,WEAPONOPTION_GROUP_LENS,WEAPONOPTION_GROUP_EMBLEM};
                        const int option=part==6?current:BG_GetWeaponOptionNumFromIndexAndGroup(current,groups[part-7]);
                        if(!SV_CACValidate_IsItemOptionPurchased(normal,weapon,option,level,rank))
                            replacement=0;
                    }
                }
            }else if(current>0 && current!=stock && j!=34){
                const int item=j==33?BG_UnlockablesGetFaceCamoItemIndex(current):current;
                if(!permitted(item))replacement=stock;
            }
            if(replacement!=current){
                DDL_SetInt(&field,replacement,reinterpret_cast<char*>(normal));
                DDL_SetInt(&field,replacement,reinterpret_cast<char*>(global));
                ++changed;
            }
        }
    }
    if(N4_BackgroundTest())BO1_Trace(va("MP classes rank=%i prestige=%i restored=%u",rank,level,changed));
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
