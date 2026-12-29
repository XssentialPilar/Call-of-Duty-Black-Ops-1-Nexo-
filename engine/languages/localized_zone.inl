// T5 PC LocalizeEntry assets. XAssetList precedes the streams. Each
// LocalizeEntry consumes eight bytes in the temporary stream; its inline
// value and key occupy the virtual stream. Offsets never become pointers.
namespace LocalizedZone {
using std::string_view;
struct Entry {
    unsigned start,after,relative,alias;
    string_view key,value;
};
static unsigned word(const Byte *p){
    unsigned v;
    memcpy(&v,p,sizeof v);
    return v;
}
static bool parse(const Byte *data,unsigned n,unsigned at,Entry &out){
    if(at>n || n-at<12 || word(data+at+4)!=0xffffffffu)return false;
    const auto token=word(data+at);
    if(token!=0xffffffffu && (token<=0x80000000u || token>0x80800000u))return false;
    unsigned cursor=at+8;
    string_view value;
    if(token==0xffffffffu){
        if(data[cursor]==255)return false;
        const auto *start=reinterpret_cast<const char*>(data+cursor);
        const auto *end=static_cast<const char*>(memchr(start,0,std::min(2048u,n-cursor)));
        if(!end)return false;
        value={start,size_t(end-start)};
        cursor+=unsigned(value.size()+1);
    }
    const auto start=cursor;
    for(;cursor<n && cursor-start<128 && data[cursor];++cursor){
        auto c=data[cursor];
        if((c<'0'||c>'9') && (c<'A'||c>'Z') && c!='_' && c!='-')return false;
    }
    if(cursor>=n || data[cursor] || cursor-start<3 || !memchr(data+start,'_',cursor-start))return false;
    out={at,cursor+1,0,token==0xffffffffu?0:token-0x80000001u,
         {reinterpret_cast<const char*>(data+start),cursor-start},value};
    return true;
}
using Rows=std::vector<Entry>;
static const Entry *target(const Rows &rows,unsigned offset){
    auto it=std::lower_bound(rows.begin(),rows.end(),offset,
        [](const Entry &e,unsigned p){return e.relative<p;});
    return it!=rows.end() && it->relative==offset && !it->alias ? &*it:nullptr;
}
// Some levels store other asset types before the localized entries. Find
// the unique common virtual base from earlier inline strings in this zone.
// Reject ambiguous references. Never reuse a previous locale's offsets.
static bool infer(const Rows &rows,unsigned &base){
    const auto it=std::find_if(rows.begin(),rows.end(),[](const Entry &e){return e.alias!=0;});
    if(it==rows.end())return true;
    unsigned matches=0,aligned=0,alignedBase=0,steps=0;
    for(auto p=rows.begin();p!=it;++p){
        if(p->alias || it->alias<p->relative)continue;
        const unsigned candidate=it->alias-p->relative;
        bool valid=true;
        for(auto a=it;a!=rows.end();++a){
            if(++steps>1000000)return false;
            if(!a->alias)continue;
            if(a->alias<candidate || a->alias-candidate>=a->relative ||
               !target(rows,a->alias-candidate)){valid=false;break;}
        }
        if(!valid)continue;
        base=candidate;
        ++matches;
        if(!(candidate%4)){alignedBase=candidate;++aligned;}
    }
    if(matches==1)return true;
    if(aligned!=1)return false;
    base=alignedBase;
    return true;
}
static bool entries(const Byte *data,unsigned n,Rows &rows){
    if(n<52)return false;
    const unsigned scripts=word(data+36),assets=word(data+44);
    if(!assets || assets>50000 || scripts>65535 || (scripts && word(data+40)!=0xffffffffu)
       || word(data+48)!=0xffffffffu || scripts>(n-52)/4)return false;
    unsigned start=52+4*scripts;
    for(unsigned i=0;i<scripts;++i){
        if(word(data+52+i*4)!=0xffffffffu)return false;
        auto *end=static_cast<const Byte*>(memchr(data+start,0,n-start));
        if(!end)return false;
        start=unsigned(end-data)+1;
    }
    if(assets>(n-start)/8)return false;
    unsigned cursor=start+assets*8;
    auto type=[&](unsigned index){return word(data+start+index*8);};
    bool anchored=type(0)==23;
    unsigned base=((start-52+3)&~3u)+assets*8;
    bool seek=!anchored;
    for(unsigned i=0;i<assets;++i){
        if(word(data+start+i*8+4)!=0xffffffffu)return false;
        if(type(i)!=23){seek=true;continue;}
        Entry item{};
        if(seek){
            while(cursor<n && !parse(data,n,cursor,item))++cursor;
            if(cursor>=n)return false;
            seek=false;
        }else if(!parse(data,n,cursor,item))return false;
        if(rows.empty() && item.alias)return false;
        item.relative=item.start-(rows.empty()?item.start:rows.front().start)-unsigned(rows.size()*8);
        rows.push_back(item);
        cursor=item.after;
    }
    if(rows.empty() || (!anchored && !infer(rows,base)))return false;
    for(auto &r:rows)if(r.alias){
        if(r.alias<base || r.alias-base>=r.relative)return false;
        const auto *p=target(rows,r.alias-base);
        if(!p){
            // Stock promotion references can point at a key, not a value.
            // Keep the menu's own localization indirection in this case.
            if(r.key.starts_with("MENU_RANK_") && r.key.ends_with("_CAPS"))continue;
            return false;
        }
        r.value=p->value;
    }
    return true;
}
static unsigned __cdecl visit(const char *path,const char *id,unsigned language,
                              unsigned budget,NexoLocale::Sink emit,void *context)try{
    constexpr unsigned cps[]={1252,1252,1252,1252,1252,1252,1252,1252,1251,1250,949,932,1250,932};
    if(!emit || language>=std::size(cps) || !budget || !path || !id)return 0;
    const auto attrs=GetFileAttributesA(path);
    if(attrs==INVALID_FILE_ATTRIBUTES || (attrs&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))return 0;
    const unsigned limit=std::min(budget,8u*1024*1024);
    std::unique_ptr<Byte[]> data(new Byte[limit]);
    const auto size=readZone(path,id,data.get(),limit);
    Rows rows;
    if(!size || !entries(data.get(),size,rows))return 0;
    wchar_t unicode[2048];
    char utf8[6144];
    for(const auto &r:rows){
        if(r.value.empty())continue;
        const char *text=r.value.data();
        if(std::any_of(r.value.begin(),r.value.end(),[](unsigned char c){return c>=128;})){
            const int used=MultiByteToWideChar(cps[language],MB_ERR_INVALID_CHARS,text,-1,unicode,int(std::size(unicode)));
            if(!used || !WideCharToMultiByte(CP_UTF8,0,unicode,used,utf8,int(std::size(utf8)),nullptr,nullptr))return 0;
            text=utf8;
        }
        if(!emit(context,r.key.data(),text))return 0;
    }
    return size;
}catch(...){return 0;}
} // namespace LocalizedZone
