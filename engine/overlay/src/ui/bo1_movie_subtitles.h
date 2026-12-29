#pragma once
#include <universal/com_stringtable.h>
#include <universal/com_memory.h>
#include <gfx_d3d/r_cinematic.h>
#include <stringed/stringed_hooks.h>
#include <database/database.h>
#include <database/db_registry.h>
#include <win32/bo1_languages.h>
#include <algorithm>
#include <cstring>

// The video table's fourth cell aliases an XString, not an identifier.
// Recover the LocalizeEntry by pointer identity, not by guessing from a
// filename or re-translating a sentence. Do not keep a live asset pointer
// after drawing. The only persistent values are names and numeric identities.
namespace NexoMovie {
struct Line {
    uintptr_t value;
    char id[128];
};
struct Index {
    Line lines[256]{};
    unsigned count=0;
    uintptr_t table=0,storage=0;
    static void __cdecl visit(XAssetHeader header,void *opaque){
        auto &out=*static_cast<Index*>(opaque);
        const auto *entry=header.localize;
        if(!entry || !entry->value || !entry->name ||
           _strnicmp(entry->name,"VIDSUBTITLES_",13) || out.count>=std::size(out.lines))return;
        const auto length=strnlen(entry->name,sizeof(Line::id));
        if(length<14 || length>=sizeof(Line::id))return;
        auto &slot=out.lines[out.count++];
        slot.value=reinterpret_cast<uintptr_t>(entry->value);
        memcpy(slot.id,entry->name,length+1);
    }
    void build(const StringTable *source){
        table=reinterpret_cast<uintptr_t>(source);
        storage=reinterpret_cast<uintptr_t>(source->values);
        count=0;
        DB_EnumXAssets(ASSET_TYPE_LOCALIZE_ENTRY,visit,this,false);
        std::sort(lines,lines+count,[](const Line &a,const Line &b){return a.value<b.value;});
    }
    const char *key(const char *value)const{
        if(!value || !*value)return nullptr;
        if(!_strnicmp(value,"VIDSUBTITLES_",13))return value;
        const auto addr=reinterpret_cast<uintptr_t>(value);
        const auto *p=std::lower_bound(lines,lines+count,addr,
            [](const Line &l,uintptr_t v){return l.value<v;});
        if(p==lines+count || p->value!=addr ||
            (p+1!=lines+count && p[1].value==addr))return nullptr;
        return p->id;
    }
};
static const StringTable *source(){
    auto *t=DB_FindXAssetHeader(ASSET_TYPE_STRINGTABLE,
        const_cast<char*>("video/subtitles.csv"),0,-1).stringTable;
    return t && t->values && t->columnCount==4 && t->rowCount>0 && t->rowCount<=2048?t:nullptr;
}
// Seconds in the retail CSV always use a decimal point. Parsing to integer
// milliseconds avoids locale-dependent atof and duplicate boundary frames.
inline bool millis(const char *s,unsigned &out){
    if(!s || !*s)return false;
    unsigned seconds=0,fraction=0,scale=100,digits=0;
    while(*s>='0' && *s<='9'){
        if(++digits>5)return false;
        seconds=10*seconds+unsigned(*s++-'0');
    }
    if(*s=='.'){
        ++s;
        if(!*s)return false;
        while(*s>='0' && *s<='9'){
            if(++digits>12)return false;
            fraction+=unsigned(*s++-'0')*scale;
            scale/=10;
        }
    }
    if(*s || !digits)return false;
    out=seconds*1000+fraction;
    return true;
}
inline const char *line(const StringTable *t,const Index &names,const char *movie,unsigned elapsed){
    if(!t || !movie || !*movie)return nullptr;
    const char *base=movie;
    for(const char *s=movie;*s;++s)if(*s=='/' || *s=='\\')base=s+1;
    size_t len=strlen(base);
    if(len>4 && !_stricmp(base+len-4,".bik"))len-=4;
    for(int r=0;r<t->rowCount;++r){
        auto *cell=t->values+r*4;
        if(!cell[0].string || _strnicmp(base,cell[0].string,len) || cell[0].string[len])continue;
        unsigned start,end;
        if(!millis(cell[1].string,start) || !millis(cell[2].string,end) ||
           elapsed<start || elapsed>=end)continue;
        const char *native=cell[3].string;
        if(!native || !*native)return nullptr;
        if(const char *key=names.key(native))
            if(const char *choice=LocalLanguage::lookup(key,true))return choice;
        return native;
    }
    return nullptr;
}
inline const char *now(){
    char movie[256]{};
    unsigned elapsed=0;
    if(!R_Cinematic_GetFilenameAndTimeInMsec(movie,sizeof movie,&elapsed) ||
       R_Cinematic_IsFinished() || !*movie)return nullptr;
    const auto *t=source();
    if(!t)return nullptr;
    static thread_local Index index;
    if(index.table!=reinterpret_cast<uintptr_t>(t) || index.storage!=reinterpret_cast<uintptr_t>(t->values))
        index.build(t);
    return line(t,index,movie,elapsed);
}
} // namespace NexoMovie
