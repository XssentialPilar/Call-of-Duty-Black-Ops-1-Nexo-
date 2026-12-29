// Included in ui_emblem.cpp after EditorCard. All local IO is performed on
// the game thread. Only canonical layer values leave this translation unit.
namespace {
using NexoLan::Cards::Wire;
struct SavedCard {
    EditorCard card;
    BO1CardStore::File file;
    Wire encoded{};
    bool ready=false, pending=false;
    DWORD retry=0;
};
SavedCard profileCards[8];

Wire EncodeCard(const EditorCard &card) {
    using namespace NexoLan::Cards;
    Wire w{};
    w[0]=1; w[1]=card.style;
    write16(w,2,card.background);
    std::memcpy(w.data()+4,card.clan,4);
    int o=16;
    for(const auto &layer:card.layers){
        write16(w,o,layer.icon); write16(w,o+2,layer.colorIdx);
        putFloat(w,o+4,layer.pos[0]); putFloat(w,o+8,layer.pos[1]);
        putFloat(w,o+12,layer.scale[0]); putFloat(w,o+16,layer.scale[1]);
        putFloat(w,o+20,layer.angle);
        w[o+24]=layer.outline?1:0; w[o+25]=layer.flip?1:0;
        o+=28;
    }
    return w;
}
bool FitsCatalog(const EditorCard &card) {
    if(!s_emblemSet || card.background < -1 || card.background>=s_emblemSet->backgroundCount)return false;
    for(const auto &layer:card.layers)
        if(layer.icon < -1 || layer.icon>=s_emblemSet->iconCount ||
           (layer.icon>=0 && unsigned(layer.colorIdx)>=unsigned(s_emblemSet->colorCount)))return false;
    return true;
}
bool DecodeCard(const Wire &w,EditorCard &card) {
    using namespace NexoLan::Cards;
    if(!valid(w))return false;
    card.style=w[1];card.background=short(readId(w,2));
    std::memcpy(card.clan,w.data()+4,4);card.clan[4]=0;
    int o=16;
    for(auto &layer:card.layers){
        layer.icon=short(readId(w,o));layer.colorIdx=short(read16(w,o+2));
        layer.pos[0]=getFloat(w,o+4); layer.pos[1]=getFloat(w,o+8);
        layer.scale[0]=getFloat(w,o+12);layer.scale[1]=getFloat(w,o+16);
        layer.angle=getFloat(w,o+20);layer.outline=w[o+24]!=0;layer.flip=w[o+25]!=0;
        o+=28;
    }
    return FitsCatalog(card);
}
void SetTag(EditorCard &card,const char *tag){
    std::memset(card.clan,0,sizeof card.clan);
    int n=0;
    if(tag)for(int i=0;i<4 && tag[i];++i){
        unsigned char c=static_cast<unsigned char>(tag[i]);
        if(NexoLan::Cards::tagChar(c))card.clan[n++]=char(c);
    }
}
bool LoadCard(unsigned id) {
    if(id>=8)return false;
    auto &p=profileCards[id];
    if(p.ready)return true;
    if(!s_emblemSet || !BO1_Home()[0] || (p.retry && LONG(GetTickCount()-p.retry)<0))return false;
    p.retry=GetTickCount()+2500;
    if(!p.file.setup(BO1_Home(),id))return false;
    auto result=p.file.load();
    EditorCard tmp;
    if(result==BO1CardStore::Result::valid){
        if(!DecodeCard(p.file.base.bytes,tmp)){BO1_Trace("Playercard catalog mismatch");return false;}
    }else if(result==BO1CardStore::Result::missing){
        // Only the primary profile may import the old global tag.
        if(!id)SetTag(tmp,Dvar_GetString("clanName"));
    }else {BO1_Trace("Playercard unavailable, preserving both copies");return false;}
    p.card=tmp;p.encoded=EncodeCard(tmp);p.ready=true;p.retry=0;
    if(!id && result==BO1CardStore::Result::valid && Dvar_FindVar("clanName"))
        Dvar_SetStringByName("clanName",p.card.clan);
    return true;
}
void FlushCard(SavedCard &p){
    if(p.file.commit(p.encoded)){
        p.pending=false;p.retry=0;
        BO1_Trace("Playercard saved and verified");
    }else{
        p.retry=GetTickCount()+2500;
        BO1_Trace("Playercard save pending");
    }
}
void PublishCard(int seat){
    int id=BO1_ProfileAt(seat);
    if(id>=0 && LoadCard(id))NexoLan::Cards::publishLocal(seat,profileCards[id].encoded);
    else NexoLan::Cards::clearLocal(seat);
}
bool StoreCard(unsigned id,const EditorCard &card) {
    if(!LoadCard(id) || !FitsCatalog(card))return false;
    auto &p=profileCards[id];
    auto w=EncodeCard(card);
    if(!NexoLan::Cards::valid(w))return false;
    if(w==p.encoded && p.file.base.revision && !p.pending)return true;
    p.card=card;p.encoded=w;p.pending=true;
    FlushCard(p);
    for(int k=0;k<4;k++)if(BO1_ProfileAt(k)==int(id))PublishCard(k);
    return true;
}
bool ReadGameCard(int slot,EditorCard &card){
    if(unsigned(slot)>=18 || !s_emblemSet)return false;
    const int local=BO1_ProfileInGame(slot);
    if(local>=0 && LoadCard(local)){card=profileCards[local].card;return FitsCatalog(card);}
    Wire w;
    return NexoLan::Cards::lookupGame(slot,w) && DecodeCard(w,card);
}
void FormatTag(const EditorCard &card,char *text,int capacity){
    if(!text || capacity<1)return;
    *text=0;
    if(!card.clan[0])return;
    if(card.style && card.style<=9 && capacity>=11)
        std::snprintf(text,capacity,"^%u[%s]^7",unsigned(card.style),card.clan);
    else if(capacity>=7)std::snprintf(text,capacity,"[%s]",card.clan);
}
struct Popup {
    int slot=-1;
    DWORD time=0;
};
Popup popups[4][2];
bool CardForMenu(int client,itemDef_s *item,EditorCard &card){
    if(!s_emblemSet || !item || !item->parent || !item->parent->window.name || unsigned(client)>=4)return false;
    const char *name=item->parent->window.name;
    if(BO1_IsPersonalCard(name)){
        const unsigned id=BO1_EditorProfileIndex();
        if(!LoadCard(id))return false;
        card=profileCards[id].card;
        return FitsCatalog(card);
    }
    const bool team=!I_stricmp(name,"teamMessageSlideOut");
    if(!team && I_stricmp(name,"playerCard") && I_stricmp(name,"playerKilled"))return false;
    auto &event=popups[client][team?1:0];
    return GetTickCount()-event.time<10000 && ReadGameCard(event.slot,card);
}
}
bool BO1_IsPersonalCard(const char *name){
    if(!name || Live_GetXuid(0))return false;
    for(const auto *own:{"menu_playercard_self","menu_playercard_self_basictraining","menu_playercards_clantag",
                         "menu_playercard_challenges","menu_fileshare_myshare","menu_fileshare_myrecentgames"})
        if(!I_stricmp(name,own))return true;
    return !I_strnicmp(name,"menu_cr_",8) && !Dvar_GetInt("ui_showFriendsCombatRecord");
}
#include "bo1_roster_rank.inl"
void BO1_CardsFrame(){
    if(!s_emblemSet || !BO1_Home()[0])return;
    for(auto &p:profileCards)if(p.pending && LONG(GetTickCount()-p.retry)>=0)FlushCard(p);
    static int last[]={-2,-2,-2,-2};
    for(int k=0;k<4;k++){
        int id=BO1_ProfileAt(k);
        if(last[k]==id || (id>=0 && !LoadCard(id)))continue;
        PublishCard(k);
        last[k]=id;
    }
    BO1_UpdateRosterRank();
}
const char *BO1_CardNotice(){
    unsigned id=BO1_EditorProfileIndex();
    if(id>=8 || !s_emblemSet || !BO1_Home()[0])return nullptr;
    auto &p=profileCards[id];
    const bool es=LocalLanguage::spanish();
    if(!p.ready && p.retry)return LocalLanguage::caption("Playercard unavailable. Existing files preserved.","Tarjeta no disponible. Se conservan los archivos.");
    if(p.pending)return LocalLanguage::caption("Playercard not saved. Retrying...","Tarjeta sin guardar. Reintentando...");
    return nullptr;
}
bool BO1_SetCardClan(const char *tag){
    if(Live_GetXuid(0))return false;
    unsigned id=BO1_EditorProfileIndex();
    if(LoadCard(id)){
        EditorCard card=profileCards[id].card;
        SetTag(card,tag);
        if(StoreCard(id,card) && !id)Dvar_SetStringByName("clanName",card.clan);
    }
    return true;
}
bool BO1_SetCardStyle(int style){
    if(Live_GetXuid(0))return false;
    unsigned id=BO1_EditorProfileIndex();
    if(unsigned(style)<=9 && LoadCard(id)){
        EditorCard card=profileCards[id].card;
        card.style=card.style==style?0:static_cast<unsigned char>(style);
        StoreCard(id,card);
    }
    return true;
}
int BO1_CardStyle(){
    const auto id=BO1_EditorProfileIndex();
    return !Live_GetXuid(0) && LoadCard(id)?int(profileCards[id].card.style):-1;
}
char *BO1_CardClan(){
    const auto id=BO1_EditorProfileIndex();
    return !Live_GetXuid(0) && LoadCard(id)?profileCards[id].card.clan:nullptr;
}
int BO1_CardBackground(int client,itemDef_s *item){
    EditorCard card;
    return CardForMenu(client,item,card)?int(card.background):-2;
}
void BO1_CardPopup(int client,int slot,bool team,char *tag,int capacity){
    if(unsigned(client)>=4)return;
    popups[client][team?1:0]={slot,GetTickCount()};
    EditorCard card;
    if(ReadGameCard(slot,card))FormatTag(card,tag,capacity);
}
void BO1_DrawRosterEmblem(int localSlot,int wireSeat,float x,float y,float side,char *clan,int capacity){
    EditorCard card;
    if(localSlot>=0){
        int id=BO1_ProfileAt(localSlot);
        if(id<0 || !LoadCard(id))return;
        card=profileCards[id].card;
    }else{
        Wire value;
        if(!NexoLan::Cards::lookup(wireSeat,value) || !DecodeCard(value,card))return;
    }
    if(!FitsCatalog(card))return;
    FormatTag(card,clan,capacity);
    // Lobby miniatures contain only the player's transparent layers. The
    // selected banner belongs to the full Playercard and its editor.
    if(std::none_of(std::begin(card.layers),std::end(card.layers),
                    [](const auto &l){return l.icon>=0;}))return;
    float w=side,h=side;
    ScrPlace_ApplyRect(&scrPlaceFull,&x,&y,&w,&h,2,2);
    const float white[]={1,1,1,1};
    CL_CompositeDrawEmblemPhysical(x,y,w,h,white,card.layers,12);
}
void BO1_ScoreClan(int slot,char *tag,int capacity){
    EditorCard card;
    if(ReadGameCard(slot,card))FormatTag(card,tag,capacity);
}
bool BO1_TestCard(unsigned id,bool second){
    if(!LoadCard(id))return false;
    auto &p=profileCards[id];
    auto &c=p.card;
    BO1_Trace(va("QA profile %u first=%d second=%d style=%d background=%d revision=%u",id,
        int(c.layers[0].icon),int(c.layers[1].icon),int(c.style),int(c.background),p.file.base.revision));
    if(p.pending || !p.file.base.revision || p.file.base.bytes!=EncodeCard(c))return false;
    if(second)return c.layers[0].icon==1 && !std::strcmp(c.clan,"TWO");
    return c.layers[0].icon==0 && c.layers[0].flip && c.layers[0].outline &&
        c.layers[0].angle==15 && c.layers[0].pos[0]==-.125f && c.layers[0].scale[0]==-.25f &&
        c.layers[1].icon==1 && c.layers[1].colorIdx==4 &&
        c.background==BG_EmblemsGetBackgroundID(2) && c.style==2 && !std::strcmp(c.clan,"ONE");
}
