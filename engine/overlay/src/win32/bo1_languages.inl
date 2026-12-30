// The language dvar also controls zone paths, fonts and IWD mounts. Keep it
// on the boot language until the next engine startup. Swap immutable text
// dictionaries instead of unloading live assets out from under the renderer.
#include <win32/bo1_local.h>
#include <win32/native4_qa.h>
#include <array>
#include <cstring>
#include "bo1_language_file.h"
#include "bo1_text.h"
#include <atomic>
#include <vector>
#include <map>
#include <set>
#include <string>
#include <memory>
#include <algorithm>
namespace LocalLanguage {
struct Locale {const char *folder,*prefix,*name;};
static constexpr Locale locales[]={
    {"english","en_","English"},{"french","fr_","Fran\347ais"},{"frenchcan","fc_","Francais (Canada)"},
    {"german","ge_","Deutsch"},{"austrian","ge_","Deutsch (AT)"},{"italian","it_","Italiano"},
    {"spanish","sp_","Espa\361ol (Espa\361a)"},{"british","br_","English (UK)"},{"russian","ru_","Russkiy"},
    {"polish","po_","Polski"},{"korean","ko_","Korean"},{"japanese","ja_","Japanese"},
    {"czech","cz_","Cestina"},{"fulljap","fj_","Japanese (Full)"},
    {"pt-BR","","Portugu\352s (BR)"},{"tr","","T\374rk\347e"},{"nl","","Nederlands"},
    {"uk","","Ukrainska"},{"zh-CN","","Chinese (Simplified)"},{"spanish-419","","Espa\361ol Latino"}
};
static_assert(sizeof locales/sizeof *locales==count);
// T5 can retain pointers returned by lookup() for a menu or a pending draw.
// Intern the values once, independently of each rebuildable dictionary.
using Table=std::map<std::string,const char *,std::less<>>;
static std::set<std::string,std::less<>> strings;
static size_t stringBytes=0;
static const char *intern(const char *v,size_t length){
    auto it=strings.find(v);
    if(it!=strings.end())return it->c_str();
    const size_t cost=length+64;
    if(cost>64u*1024u*1024u-stringBytes)return nullptr;
    auto added=strings.emplace(v,length);
    stringBytes+=cost;
    return added.first->c_str();
}
static std::unique_ptr<Table> tables[count];
static std::atomic<const Table *> published[count]{};
static std::atomic<unsigned> readers{0};
struct ReadAccess {
    ReadAccess(){readers.fetch_add(1);}
    ~ReadAccess(){readers.fetch_sub(1);}
};
static std::vector<std::unique_ptr<Table>> retired;
static void publish(int i,std::unique_ptr<Table> next){
    if(tables[i] && *tables[i]==*next)return;
    auto old=std::move(tables[i]);
    tables[i]=std::move(next);
    published[i].store(tables[i].get());
    if(old)retired.emplace_back(std::move(old));
    if(!readers.load())retired.clear();
}
static constexpr int nativeCount=14;
// Stock language IDs are persisted by T5. Slot 6 (Castilian) has
// no NEXO pack. Use Latin American Spanish for NEXO-only labels
// while a real Castilian pack supplies the base game.
static constexpr int col[]={0,2,-1,3,-1,4,-1,-1,9,8,11,12,-1,-1,5,7,6,10,13,1};
static constexpr int interfaceLocale(int i){return i==6?latinAmerica:i;}
static_assert(sizeof(col)/sizeof(*col)==count);
#include "bo1_menu_words.inc"
const char *trackText(unsigned row){
    static constexpr const char *words[][1]={
#include "bo1_track_text.inc"
    };
    const int i=interfaceLocale(current(Game));
    if(row>=sizeof(words)/sizeof(*words))return "";
    if(extensions(i))if(const auto *translated=NexoText::literal(col[i],words[row][0]))return translated;
    return words[row][0];
}
bool bundled(int i){return unsigned(i)<count && NexoText::prepare(col[i]);}
bool enabled(){return NexoLocale::service!=nullptr;}
bool extensions(int i){
    return enabled() && unsigned(i)<count && col[i]>=0 &&
           (NexoLocale::service->extensions()&(1u<<col[i]));
}
static bool bundledSubtitles(int i){
    return enabled() && unsigned(i)<count && col[i]>=1 &&
           (NexoLocale::service->subtitleMask()&(1u<<col[i]));
}
bool selectable(Kind k,int i){
    if(!enabled() || unsigned(i)>=count)return false;
    if(k==Game)return installed(k,i) || (i!=0 && bundled(i));
    if(k==Subtitle)return installed(k,i) || bundledSubtitles(i);
    return installed(k,i);
}
const char *menu(const char *en){
    const int i=interfaceLocale(current(Game));
    if(!en || !extensions(i) || i==0)return en;
    if(loc_forceEnglish && loc_forceEnglish->current.enabled)return en;
    if(const char *full=NexoText::literal(col[i],en))return full;
    for(auto &term:menuWords)if(!_stricmp(term[0],en))
        if(const auto *word=NexoText::literal(col[i],term[0]))return word;
    return en;
}

const char *caption(const char *en,const char *es){
    const char *selected=menu(en);
    if(selected==en && es && spanish() && !(loc_forceEnglish && loc_forceEnglish->current.enabled))return es;
    return selected;
}
static std::atomic<bool> found[3][count]{};
static std::atomic<int> chosen[3]{{-1},{-1},{-1}};
// Text cached outside the menu (notably the four local weapon HUDs) must
// follow both user changes and live replacement/withdrawal of a dictionary.
static std::atomic<unsigned> textEpoch{1};
unsigned textRevision(){
    const unsigned flags=(loc_forceEnglish && loc_forceEnglish->current.enabled)?1u:0u;
    return (textEpoch.load(std::memory_order_acquire)<<1)|flags;
}
static std::atomic<int> boot{-1};
static std::string base;
static int number(const char *name){
    if(name)for(int i=0;i<count;++i)if(!_stricmp(name,locales[i].folder))return i;
    return -1;
}
const char *identifier(int i){return unsigned(i)<count?locales[i].folder:"";}
bool spanish(){const int id=display();return id==6 || id==latinAmerica;}
const char *label(int i){
    static constexpr const char *names[][1]={
#include "bo1_language_labels.inc"
    };
    static_assert(sizeof(names)/sizeof(*names)==count);
    if(unsigned(i)>=count)return "-";
    const int lang=interfaceLocale(current(Game));
    if(extensions(lang))
        if(const auto *word=NexoText::literal(col[lang],names[i][0]))return word;
    return locales[i].name;
}
int current(Kind kind){return chosen[kind].load();}
int display(){
    const int selected=current(Game);
    return selected>=0?selected:(loc_language?SEH_GetCurrentLanguage():0);
}
bool installed(Kind kind,int i){return unsigned(i)<count && found[kind][i];}
using LanguageFile::read;
static bool known(const char *s){return number(s)>=0;}
static std::string trackFile(){return base+"\\localization.txt";}
static bool storeTracks(Kind kind,int choice,bool initial=false){
    auto code=[&](Kind k){
        if(initial && k==Voice)return "auto";
        const int id=k==kind?choice:current(k);
        return selectable(k,id)?identifier(id):"auto";
    };
    using Edit=LanguageFile::WriteTrack;
    const auto edit=kind==Game?Edit::Game:kind==Voice?Edit::Voice:Edit::Subtitle;
    return LanguageFile::update(trackFile(),code(Game),known,code(Voice),code(Subtitle),edit);
}
// DB_BuildOSPath uses the mounted dvar for the folder. The companion
// prefix comes from the boot language, independently of menu translations.
int mapFolder(){
    const int slot=loc_language?SEH_GetCurrentLanguage():number(Win_GetLanguage());
    return unsigned(slot)<nativeCount ? (slot==4?3:slot) : -1;
}
bool mapLanguage(const char *name,ZoneStamp *cache){
    const ZoneStamp prior=cache?*cache:ZoneStamp{};
    if(cache)*cache={};
    const int i=number(Win_GetLanguage());
    const int folder=mapFolder();
    if(unsigned(i)>=nativeCount || folder<0 || !name || !*name)return false;
    if(!enabled())return false;
    const std::string path=std::string(Sys_DefaultInstallPath())+"/zone/"+locales[folder].folder+"/"+locales[i].prefix+name+".ff";
    // A live change-notification handle cannot prove the last reader still
    // has access. Reopen even on quiet polls and pin the file through readZone.
    HANDLE h=CreateFileA(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                         FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    struct Pin { HANDLE file; ~Pin(){CloseHandle(file);} } pin{h};
    BY_HANDLE_FILE_INFORMATION data{};
    if(!GetFileInformationByHandle(h,&data) || data.nFileSizeHigh || !data.nFileSizeLow ||
       (data.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))return false;
    FILE_BASIC_INFO times{};
    const bool reusable=cache && GetFileInformationByHandleEx(h,FileBasicInfo,&times,sizeof times)
        && times.ChangeTime.QuadPart && (data.nFileIndexHigh || data.nFileIndexLow);
    const ZoneStamp stamp{data.dwVolumeSerialNumber,data.nFileIndexHigh,data.nFileIndexLow,
        data.nFileSizeLow,data.ftLastWriteTime.dwHighDateTime,data.ftLastWriteTime.dwLowDateTime,
        times.ChangeTime.QuadPart,folder,i};
    if(reusable && prior==stamp){*cache=stamp;return true;}
    // No eager zero fill of 8 MiB for each of the twenty optional maps.
    constexpr unsigned size=8*1024*1024;
    std::unique_ptr<unsigned char[]> bytes(new(std::nothrow) unsigned char[size]);
    if(!bytes || !NexoLocale::service->readZone(path.c_str(),name,bytes.get(),size))return false;
    if(reusable)*cache=stamp;
    return true;
}
static bool canMount(int i,const std::string &root){
    if(unsigned(i)>=nativeCount)return false;
    if(i==4)i=3; // Austrian uses German's resources.
#ifdef KISAK_MP
    if(i==13)return false;
#endif
    return enabled() && (NexoLocale::service->inspect(root.c_str(),unsigned(i),0,nullptr,nullptr)&1u);
}
static bool bootable(int i){return canMount(i,base);}
// localization.txt is consumed before the dvars, graphics and menu exist.
// Keep the requested UI locale separate from the fallback mounted FF language.
static std::atomic<int> startupText{-1};
const char *systemText(const char *key){
    if(!enabled() || !key || strncmp(key,"WIN_",4))return nullptr;
    int i=current(Game);
    if(i<0)i=startupText.load();
    // Keep the user's native WIN_* messages for the mounted language.
    // Castilian must never redirect a stock text to the Latin UI.
    if(unsigned(i)>=count || i==0 || i==6 || !bundled(i) ||
       i==number(Win_GetLanguage()) || installed(Game,i))return nullptr;
    return NexoText::find(col[i],key);
}
const char *assetLanguage(const char *requested){
    // A UI identifier (e.g. spanish-419) must never be used as a fastfile
    // directory or passed as a language index to the original engine.
    if(!enabled())return nullptr;
    const int id=number(requested);
    startupText.store(id);
    const std::string root=Sys_DefaultInstallPath();
    if(canMount(id,root))return identifier(id);
    for(int i=0;i<nativeCount;++i)
        if(i!=id && i!=4 && canMount(i,root))return identifier(i);
    return nullptr; // partial SP/MP installs still use the original per-mode probe
}
static bool cue(const char *key){
    return strstr(key,"_VOX_") || !strncmp(key,"VIDSUBTITLES_",13) || !strncmp(key,"SUBTITLES_",10);
}
// T5 has three unrelated percent conventions. Keep the non-mounted
// retail language only if its exact format matches the consumer.
static bool formatMatches(const char *key,const char *value){
    const auto *p=strchr(value,'%');
    auto is=[&](const char *s){return !strcmp(s,key);};
    for(auto id:{"SCRIPT_PLUS_AMOUNT","SCRIPT_MINUS_AMOUNT","MP_PLUS_AMOUNT",
                 "MP_MINUS_AMOUNT","MP_EMPTY","MP_NULL","MP_IS_PLATOON_LEADER",
                 "MP_JOINED_AUTO","MP_JOINED_ONE","MP_JOINED_TWO","MP_RANK_REQUIRED",
                 "MP_POINTS_TO_WIN"})
        if(is(id))return p && p[1]=='s' && !strchr(p+2,'%');
    if(is("SCRIPT_COLLECTIBLE_FOUND")){
        if(!p || p[1]!='1')return false;
        const auto *second=strchr(p+2,'%');
        return second && second[1]=='2' && !strchr(second+2,'%');
    }
    if(!p)return true;
    // Literal percentages here are displayed by the string replacement
    // path. Forbid extra percent tokens and printf conversion specifiers.
    if(strchr(p+1,'%') || (p[1] && !strchr(" \t\n).,!:;-",p[1]) && (unsigned char)p[1]<128))
        return false;
    for(auto id:{"MENU_TESTINGBANDWIDTH","MPUI_CONTRACT_PROGRESS_SHORT","MP_PERCENT",
                 "STATS_STATSMILESTONE_PROGRESS","PERKS_CHALLENGE_PROGRESS",
                 "CUSTOM_VALUE_100_PER_DEFAULT","TICKER_COUNTERS_FILLINGGRAVEYARD",
                 "TICKER_COUNTERS_MONEYSPENT_IRELAND","TICKER_COUNTERS_MONEYSPENT_BULGARIA",
                 "TICKER_COUNTERS_MONEYSPENT_INDIA","TICKER_COUNTERS_MONEYSPENT_US",
                 "TICKER_COUNTERS_MONEYSPENT_WORLD"})
        if(is(id))return true;
    return false;
}
static int __cdecl collect(void *context,const char *key,const char *value)noexcept{
    try{
        auto &t=*static_cast<Table*>(context);
        if(t.size()>=50000)return 0;
        if(!cue(key) && !formatMatches(key,value))return 1;
        const auto *text=intern(value,strlen(value));
        if(!text)return 0;
        t.insert_or_assign(key,text);
        return 1;
    }catch(...){return 0;}
}
static bool index(int i,bool reload){
    if(!reload && tables[i])return true;
    auto t=std::make_unique<Table>();
#ifdef KISAK_MP
    const int mp=1;
#else
    const int mp=0;
#endif
    // Share the exact same decision about native tracks with setup.
    const unsigned tracks=NexoLocale::service->inspect(base.c_str(),unsigned(i),mp,collect,t.get());
    if(!tracks)t->clear();
    if(tracks && N4_BackgroundTest())BO1_Trace(va("Language %s keys=%u native=%u",locales[i].folder,unsigned(t->size()),tracks));
    if(!(tracks&1u))found[Game][i]=false;
    if(!(tracks&2u))found[Subtitle][i]=false;
    publish(i,std::move(t));
    found[Subtitle][i]=(tracks&2u)!=0;
    found[Game][i]=(tracks&1u)!=0;
    return true;
}
static bool ini(char *dest){
    const char *home=BO1_Home();
    if(!home || !*home)return false;
    const int n=snprintf(dest,MAX_PATH,"%s\\mandos.ini",home);
    return n>0 && n<MAX_PATH;
}
static const char *pref(Kind k){return k==Game?"InterfaceLanguage":k==Voice?"VoiceLanguage":"SubtitleLanguage";}
static unsigned arm();
static unsigned observedVoices=0;
static void scanTracks(bool reload){
    if(!BO1_Local() || !loc_language)return;
    if(!enabled()){
        // The unmodified boot language still comes from normal T5 setup.
        const int fallback=number(Win_GetLanguage());
        // No DLL means no voice redirection. In particular, an unmounted
        // locale (-1) must never be used by the streaming thread as a slot.
        chosen[Game].store(unsigned(fallback)<nativeCount?fallback:-1);
        chosen[Voice].store(-1);
        chosen[Subtitle].store(-1);
        return;
    }
    NexoLocale::service->refresh(0);
    observedVoices=NexoLocale::service->voiceMask(reload?1:0);
    if(boot<0){
        const int mounted=number(Win_GetLanguage());
        if(unsigned(mounted)>=nativeCount)return;
        boot.store(mounted);
        base=Sys_DefaultInstallPath();
        chosen[Game]=mounted;
        arm();
    }
    for(int step=-1;step<nativeCount;++step){
        if(step==boot)continue;
        const int i=step<0?boot.load():step;
        if(unsigned(i)>=nativeCount)continue;
        if(i==4 && boot!=4)continue; // Austrian uses German paths
#ifdef KISAK_MP
        if(i==13)continue;
#endif
        index(i,reload);
        found[Voice][i]=hasVoice(i,nullptr);
    }
    if(!readers.load())retired.clear();
    LanguageFile::Tracks tracks;
    const bool readable=LanguageFile::load(trackFile(),tracks,known);
    // A stock first line describes the mounted data, not a NEXO choice.
    // Keep manual NEXO blocks and legacy profile settings authoritative.
    const bool stock=readable && !tracks.marked && number(tracks.game.c_str())==boot.load();
    bool initialize=stock;
    char path[MAX_PATH];
    for(auto k:{Game,Voice,Subtitle}){
        char code[32]{};
        if(ini(path))GetPrivateProfileStringA("Profiles",pref(k),"",code,sizeof code,path);
        int value=number(code);
        const bool legacy=value>=0;
        if(legacy)initialize=false;
        bool detect=stock && !legacy;
        if(readable && tracks.marked){
            const auto &entry=k==Game?tracks.game:k==Voice?tracks.voice:tracks.subtitle;
            value=number(entry.c_str());
            detect=k!=Game && entry=="auto";
        }else if(readable && k==Game && !legacy){
            value=number(tracks.game.c_str());
        }
        // Upgrade the former bundled Spanish UI preference only. Never
        // reinterpret a user's voice or subtitle choice as another locale.
        if(k==Game && legacy && !tracks.marked && value==6 && !installed(Game,6) && bundled(latinAmerica))
            value=latinAmerica;
        if(detect){
            unsigned choices=0;
            for(int i=0;i<count;++i)if(selectable(k,i))choices|=1u<<i;
            const int match=NexoLocale::service->preferred(choices);
            if(selectable(k,match))value=match;
        }
        if(!selectable(k,value)){
            value=selectable(k,boot)?boot.load():-1;
            if(value<0)for(int n=0;n<count;++n)if(selectable(k,n)){value=n;break;}
        }
        if(k==Game && bundled(value) && !NexoText::prepare(col[value]))value=boot;
        chosen[k].store(value,std::memory_order_release);
    }
    // Write once through the same atomic transaction as the menu. If the
    // install is read-only, retain these choices in memory. Keep "auto" for
    // voice banks which may still be undergoing background validation.
    if(initialize && selectable(Game,current(Game))){
        const bool stored=storeTracks(Game,current(Game),true);
        if(N4_BackgroundTest())BO1_Trace(stored?"Initial language saved":"Initial language in memory");
    }
    if(N4_BackgroundTest())BO1_Trace(va("Tracks game=%i voice=%i subtitles=%i initial=%i",
        current(Game),current(Voice),current(Subtitle),int(initialize)));
    textEpoch.fetch_add(1,std::memory_order_release);
}
void scan(){scanTracks(false);}
// Re-enumerate only after the installation changes, outside gameplay.
// Keep published dictionaries alive for native UI pointers retained by T5.
static HANDLE watch[]={INVALID_HANDLE_VALUE,INVALID_HANDLE_VALUE,INVALID_HANDLE_VALUE};
static unsigned arm(){
    static constexpr const char *folders[]={"\\zone","\\main","\\main_shared"};
    static_assert(std::size(folders)==std::size(watch));
    // main_shared is optional. Do not reopen a missing directory every
    // rendered frame while the language menu is visible.
    static DWORD lastAttempt=GetTickCount()-500u;
    const DWORD now=GetTickCount();
    if(now-lastAttempt<500u)return 0;
    lastAttempt=now;
    unsigned added=0;
    for(unsigned i=0;i<std::size(watch);++i)if(watch[i]==INVALID_HANDLE_VALUE){
        watch[i]=FindFirstChangeNotificationA((base+folders[i]).c_str(),TRUE,
            FILE_NOTIFY_CHANGE_FILE_NAME|FILE_NOTIFY_CHANGE_DIR_NAME|FILE_NOTIFY_CHANGE_SIZE|FILE_NOTIFY_CHANGE_LAST_WRITE);
        if(watch[i]!=INVALID_HANDLE_VALUE)added|=1u<<i;
    }
    return added;
}
void refresh(){
    if(boot<0 || !enabled())return;
    unsigned changed=arm();
    const unsigned before=NexoLocale::service->available();
    const unsigned cues=NexoLocale::service->subtitleMask();
    const unsigned extras=NexoLocale::service->extensions();
    const bool packsChanged=NexoLocale::service->refresh(0)!=before ||
                            NexoLocale::service->subtitleMask()!=cues ||
                            NexoLocale::service->extensions()!=extras;
    for(unsigned i=0;i<std::size(watch);++i){
        auto &h=watch[i];
        if(h==INVALID_HANDLE_VALUE || WaitForSingleObject(h,0)!=WAIT_OBJECT_0)continue;
        changed|=1u<<i;
        if(!FindNextChangeNotification(h)){FindCloseChangeNotification(h);h=INVALID_HANDLE_VALUE;}
    }
    if(changed&1u){
        scanTracks(true);
        return;
    }
    // Archive changes require a voice inventory probe, not a full zone scan.
    // Continue polling after notification to publish background completion.
    const unsigned voices=NexoLocale::service->voiceMask(changed?1:0);
    if(packsChanged || voices!=observedVoices)scanTracks(false);
}
bool choose(Kind kind,int i){
    refresh();
    if(!selectable(kind,i))return false;
    if(kind==Game && installed(Game,i) && !bootable(i))return false;
    // One atomic replacement commits all three settings. No separate INI
    // writes can leave a newer track choice paired with an older locale.
    if(kind==Game && bundled(i) && !NexoText::prepare(col[i]))return false;
    if(!storeTracks(kind,i))return false;
    chosen[kind]=i;
    if(kind==Game)textEpoch.fetch_add(1,std::memory_order_release);
    return true;
}
const char *lookup(const char *key,bool subtitle){
    if(!enabled() || !key || !*key || (loc_forceEnglish && loc_forceEnglish->current.enabled))return nullptr;
    char upper[128];
    size_t n=0;
    while(key[n] && n+1<sizeof upper){
        const char c=key[n];
        upper[n++]=(c>='a' && c<='z')?char(c-'a'+'A'):c;
    }
    if(key[n])return nullptr;
    upper[n]=0;
    subtitle=subtitle || cue(upper);
    const int i=current(subtitle?Subtitle:Game);
    if(unsigned(i)>=count)return nullptr;
    const int ui=interfaceLocale(i);
    // Extension strings are separate files, so they remain localized even
    // when setup intentionally skipped the translation of a retail track.
    const bool supplemental=!subtitle && extensions(ui) && NexoText::find(0,upper);
    if(!subtitle && extensions(ui) && !strncmp(upper,"OPENBLOPS_",10))
        return NexoText::find(col[ui],upper);
    // Entries in the English pack supplement missing stock references only.
    if(i==boot){
        if(subtitle && !installed(Subtitle,i) && cue(upper) && bundledSubtitles(i))
            return NexoLocale::service->subtitle(unsigned(col[i]),upper);
        if(!subtitle && !installed(Game,i) && bundled(i))return NexoText::find(col[i],upper);
        return supplemental?NexoText::find(col[ui],upper):nullptr;
    }
    if(!subtitle && bundled(i) && !installed(Game,i)){
        if(const auto *word=NexoText::find(col[i],upper))return word;
        const auto it=std::lower_bound(std::begin(menuKeys),std::end(menuKeys),upper,
            [](const MenuTerm &entry,const char *s){return strcmp(entry.key,s)<0;});
        if(it!=std::end(menuKeys) && !strcmp(it->key,upper))return NexoText::literal(col[i],menuWords[it->row][0]);
    }
    if(installed(subtitle?Subtitle:Game,i)){
        ReadAccess active;
        if(const auto *t=published[i].load()){
            const auto it=t->find(upper);
            if(it!=t->end())return it->second;
        }
    }
    // When the user owns a complete stock track its wording takes
    // priority. Never substitute UI tokens, or switch its linked audio.
    if(subtitle && cue(upper) && !installed(Subtitle,i) && bundledSubtitles(i))
        return NexoLocale::service->subtitle(unsigned(col[i]),upper);
    return supplemental?NexoText::find(col[ui],upper):nullptr;
}
static bool spoken(const char *suffix){
    // DDS includes combat barks. MID contains Hudson's recorded dialogue.
    // The same archives contain music and ambient TV effects as well.
    if(!suffix || (*suffix!='/' && *suffix!='\\') || _strnicmp(suffix+1,"sound",5) ||
       (suffix[6]!='/' && suffix[6]!='\\'))return false;
    const char *group=suffix+7;
    for(auto name:{"vox","voiceovers","dds","mid"}){
        const size_t n=strlen(name);
        if(!_strnicmp(group,name,n) && (group[n]=='/' || group[n]=='\\') && group[n+1])return true;
    }
    return false;
}
int voicePath(const char *name){
    const int i=current(Voice);
    const int mounted=boot.load();
    if(!enabled() || unsigned(mounted)>=nativeCount || unsigned(i)>=nativeCount ||
       i==mounted || !name)return -1;
    const auto *lang=locales[i].folder;
    const size_t len=strlen(lang);
    return !_strnicmp(name,lang,len) && spoken(name+len) ? i:-1;
}
// A primed stream keeps the path it was assigned. A player may have
// changed the voice language again by the time the stream worker reads it.
int speechStream(const char *path){
    if(!enabled() || !path || unsigned(boot.load())>=nativeCount)return -1;
    for(int i=0;i<nativeCount;++i){
        if(i==boot)continue;
        const auto *lang=locales[i].folder;
        const auto n=strlen(lang);
        if(!_strnicmp(path,lang,n) && spoken(path+n))return i;
    }
    return -1;
}
bool dub(const char *name,char *dest,int size){
    const int i=current(Voice);
    const int mounted=boot.load();
    if(!enabled() || unsigned(mounted)>=nativeCount || unsigned(i)>=nativeCount ||
       i==mounted || !name)return false;
    const auto *from=locales[mounted].folder;
    size_t len=strlen(from);
    if(!dest || size<2 || _strnicmp(name,from,len) || !spoken(name+len))return false;
    const int n=snprintf(dest,size,"%s%s",locales[i].folder,name+len);
    return n>0 && n<size && hasVoice(i,dest);
}
}
