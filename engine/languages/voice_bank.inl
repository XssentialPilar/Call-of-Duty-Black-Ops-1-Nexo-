// T5 stores streaming speech in ZIP_STORED members, with a 2096-byte
// snd_asset header rather than a RIFF header. Index on a low priority thread.
// Never remount fs_searchpaths while another thread may be walking it.
namespace Speech {
constexpr std::string_view ids[]={
    "english","french","frenchcan","german","austrian","italian","spanish","british",
    "russian","polish","korean","japanese","czech","fulljap"
};
// Only base-game families. No DLC, songs, sound effects or asset-directory
// names can supply missing evidence of a playable campaign, MP or Zombies dub.
constexpr std::string_view families[]={
    "dds/","vox/mpl/","vox/mp/","vox/scripted/cuba/","vox/scripted/vorkuta/",
    "vox/scripted/pentagon/","vox/scripted/fullahead/","vox/scripted/flashpoint/",
    "vox/scripted/khe_sanh/","vox/scripted/hue_city/","vox/scripted/kowloon/",
    "vox/scripted/river/","vox/scripted/creek_1/","vox/scripted/wmd_sr71/",
    "vox/scripted/wmd/","vox/scripted/pow/","vox/scripted/rebirth/",
    "vox/scripted/int_escape/","vox/scripted/underwaterbase/",
    "vox/scripted/zombie_pentagon/","vox/scripted/zombie_theater/"
};
constexpr unsigned required=(1u<<std::size(families))-1;
struct Entry {
    std::string key;
    unsigned offset,length;
};
struct File {
    std::wstring path;
    unsigned locale{},length{};
    Stamp stamp{};
    bool operator==(const File &)const=default;
};
struct Bank {
    File file;
    std::vector<Entry> clips;
    unsigned coverage=0;
};
struct Catalog {
    std::vector<std::shared_ptr<const Bank>> banks;
    unsigned mask=0;
};
struct Request {
    std::vector<File> files;
    unsigned bad=0;
    bool operator==(const Request &)const=default;
};
static unsigned get16(const Byte *p){return p[0]|unsigned(p[1])<<8;}
static unsigned get32(const Byte *p){return get16(p)|(get16(p+2)<<16);}
static bool read(HANDLE h,unsigned offset,Byte *dst,unsigned n){
    LARGE_INTEGER pos{};pos.QuadPart=offset;
    DWORD got=0;
    return SetFilePointerEx(h,pos,nullptr,FILE_BEGIN) &&
        ReadFile(h,dst,n,&got,nullptr) && got==n;
}
static unsigned id(const wchar_t *leaf){
    if(_wcsnicmp(leaf,L"localized_",10))return ~0u;
    const wchar_t *p=leaf+10,*end=wcschr(p,L'_');
    if(!end || _wcsnicmp(end,L"_iw",3))return ~0u;
    const wchar_t *num=end+3;
    if(*num==L'd' || *num==L'D')++num;
    const auto *begin=num;
    while(*num>=L'0' && *num<=L'9')++num;
    if(begin==num || num-begin>4 || _wcsicmp(num,L".iwd"))return ~0u;
    for(unsigned i=0;i<std::size(ids);++i){
        const auto code=ids[i];
        if(size_t(end-p)!=code.size())continue;
        size_t j=0;
        while(j<code.size() && p[j]<128 && (p[j]|32)==code[j])++j;
        if(j==code.size())return i;
    }
    return ~0u;
}
static Request inventory(){
    Request result;
    const std::wstring root=gameDir();
    if(root.empty())return result;
    const auto main=root+L"\\main\\";
    WIN32_FIND_DATAW data{};
    struct Find {
        HANDLE h;
        ~Find(){if(h!=INVALID_HANDLE_VALUE)FindClose(h);}
    } find{FindFirstFileW((main+L"localized_*.iwd").c_str(),&data)};
    if(find.h==INVALID_HANDLE_VALUE)return result;
    do{
        const unsigned locale=id(data.cFileName);
        if(locale>=std::size(ids))continue;
        if(result.files.size()>=512)return {{},~0u};
        const auto file=main+data.cFileName;
        Handle stream(openRead(file));
        File item{file,locale,data.nFileSizeLow};
        if(data.nFileSizeHigh || item.length<22 || !identify(stream,item.length,item.stamp)){
            result.bad|=1u<<locale;
            continue;
        }
        result.files.push_back(std::move(item));
    }while(FindNextFileW(find.h,&data));
    if(GetLastError()!=ERROR_NO_MORE_FILES)return {{},~0u};
    std::sort(result.files.begin(),result.files.end(),[](auto &a,auto &b){return a.path<b.path;});
    return result;
}
static bool canon(std::string_view name,char (&key)[260]){
    if(name.empty() || name.size()>=sizeof key)return false;
    size_t n=0;
    for(unsigned char c:name){
        if(c<32 || c>=127 || c==':')return false;
        key[n++]=char(c=='\\'?'/':(c>='A' && c<='Z'?c+32:c));
    }
    key[n]=0;
    const std::string_view s(key,n);
    return s.ends_with(".wav") && s.find("..")==s.npos && s.find("//")==s.npos;
}
static std::string_view tail(unsigned locale,std::string_view name){
    if(locale>=std::size(ids) || !name.starts_with(ids[locale]))return {};
    name.remove_prefix(ids[locale].size());
    if(!name.starts_with("/sound/"))return {};
    name.remove_prefix(7);
    if(name.starts_with("vox/") || name.starts_with("dds/") ||
       name.starts_with("voiceovers/") || name.starts_with("mid/"))return name;
    return {};
}
static bool packet(const Byte *p,unsigned bytes){
    if(bytes<=2096 || bytes>64*1024*1024 || get32(p)!=1 || !get32(p+4) ||
       get32(p+8)<8000 || get32(p+8)>96000 ||
       (get32(p+12)!=1 && get32(p+12)!=2) || get32(p+16)!=2096 ||
       get32(p+20)!=67072 || get32(p+24)!=536576 || get32(p+28)!=6 ||
       get32(p+40)>512)return false;
    const unsigned payload=get32(p+48);
    if(!payload || payload>bytes-2096)return false;
    unsigned size=payload+2096;
    if((get32(p+36)&1u) && payload>0x106000)
        size+=(536576-size%536576)%536576;
    return size==bytes;
}
static bool verify(Bank &bank,Byte *scratch){
    const File &file=bank.file;
    Handle h(openRead(file.path));
    Stamp stamp;
    if(!identify(h,file.length,stamp) || stamp!=file.stamp)return false;
    const unsigned last=(std::min)(file.length,65557u);
    if(!read(h,file.length-last,scratch,last))return false;
    unsigned end=last-22;
    while(get32(scratch+end)!=0x06054b50 || end+22+get16(scratch+end+20)!=last){
        if(!end)return false;
        --end;
    }
    const Byte *footer=scratch+end;
    const unsigned entries=get16(footer+10),size=get32(footer+12),start=get32(footer+16);
    if(get32(footer+4) || get16(footer+8)!=entries || entries==65535 ||
       size>16u*1024*1024 || size<46u*entries || !size ||
       uint64_t(start)+size!=uint64_t(file.length-last)+end)return false;
    std::vector<Byte> table(size);
    if(!read(h,start,table.data(),size))return false;
    unsigned pos=0;
    for(unsigned j=0;j<entries;++j){
        if(quit.load() || size-pos<46)return false;
        const Byte *c=table.data()+pos;
        if(get32(c)!=0x02014b50 || get16(c+34))return false;
        const unsigned n=get16(c+28);
        pos+=46+n+get16(c+30)+get16(c+32);
        if(pos>size)return false;
        const std::string_view path(reinterpret_cast<const char*>(c+46),n);
        char key[260];
        if(!canon(path,key))continue;
        const auto suffix=tail(file.locale,key);
        if(suffix.empty())continue;
        const unsigned bytes=get32(c+24),at=get32(c+42);
        if((get16(c+8)&~0x808u) || get16(c+10) || get32(c+20)!=bytes ||
           uint64_t(at)+30+n+bytes>start || bytes<=2096 ||
           !read(h,at,scratch,30+n) || get32(scratch)!=0x04034b50 ||
           get16(scratch+6)!=get16(c+8) || get16(scratch+8) ||
           get16(scratch+26)!=n || memcmp(scratch+30,c+46,n))return false;
        if(!(get16(c+8)&8u) && (get32(scratch+14)!=get32(c+16) ||
           get32(scratch+18)!=bytes || get32(scratch+22)!=bytes))return false;
        const uint64_t offset=uint64_t(at)+30+n+get16(scratch+28);
        if(offset+bytes>start)return false;
        unsigned checksum=0;
        for(unsigned chunk=0;chunk<bytes;){
            const auto count=(std::min)(bytes-chunk,256u*1024);
            if(quit.load() || !read(h,unsigned(offset)+chunk,scratch,count) ||
               (!chunk && !packet(scratch,bytes)))return false;
            checksum=crc32(checksum,scratch,count);
            chunk+=count;
        }
        if(checksum!=get32(c+16))return false;
        for(unsigned g=0;g<std::size(families);++g)
            if(suffix.starts_with(families[g]))bank.coverage|=1u<<g;
        bank.clips.push_back({key,unsigned(offset),bytes});
    }
    std::sort(bank.clips.begin(),bank.clips.end(),[](auto &a,auto &b){return a.key<b.key;});
    return pos==size && identify(h,file.length,stamp) && stamp==file.stamp;
}

static std::mutex gate;
static Request requested;
static std::atomic<unsigned> users{0};
static std::atomic<const Catalog*> view{nullptr};
static std::unique_ptr<Catalog> current;
static std::vector<std::unique_ptr<Catalog>> pending;
static std::atomic<unsigned> ready{0},generation{0};
static HANDLE event=nullptr,thread=nullptr;
static DWORD checked=0;
static unsigned __stdcall run(void*)try{
    SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
    auto data=std::make_unique<Byte[]>(256*1024);
    while(!quit.load() && WaitForSingleObject(event,INFINITE)==WAIT_OBJECT_0){
        Request next;
        unsigned ticket;
        {
            std::lock_guard lock(gate);
            next=requested;
            ticket=generation.load();
        }
        auto built=std::make_unique<Catalog>();
        unsigned groups[std::size(ids)]{},bad=next.bad;
        auto &items=built->banks;
        size_t total=0;
        for(const auto &file:next.files){
            if(quit.load() || ticket!=generation.load())break;
            const unsigned loc=file.locale;
            if(bad&(1u<<loc))continue;
            std::shared_ptr<const Bank> bank;
            if(current)for(const auto &b:current->banks)
                if(b->file==file){bank=b;break;}
            if(!bank){
                auto readBank=std::make_shared<Bank>();
                readBank->file=file;
                if(!verify(*readBank,data.get())){bad|=1u<<loc;continue;}
                bank=std::move(readBank);
            }
            if((total+=bank->clips.size())>450000){bad=~0u;break;}
            groups[loc]|=bank->coverage;
            items.push_back(std::move(bank));
        }
        for(unsigned i=0;i<std::size(ids);++i)
            if(groups[i]==required && !(bad&(1u<<i)))built->mask|=1u<<i;
        std::lock_guard lock(gate);
        if(ticket!=generation.load() || quit.load())continue;
        auto prev=std::move(current);
        current=std::move(built);
        view.store(current.get());
        ready.store(current->mask);
        if(prev)pending.push_back(std::move(prev));
        if(!users.load())pending.clear();
    }
    return 0;
}catch(...){ready.store(0);return 1;}

// The menu thread only compares file identities. Remove changed locales before
// returning, including during a partial download. Keep other choices usable.
static unsigned __cdecl poll(int force)try{
    if(quit.load())return 0;
    if(!thread){
        if(!event)event=CreateEventW(nullptr,FALSE,FALSE,nullptr);
        if(!event)return 0;
        thread=reinterpret_cast<HANDLE>(_beginthreadex(nullptr,0,run,nullptr,0,nullptr));
        if(!thread)return 0;
        force=1;
    }
    if(WaitForSingleObject(thread,0)!=WAIT_TIMEOUT)return 0;
    const DWORD now=GetTickCount();
    if(force || now-checked>=2500){
        checked=now;
        auto next=inventory();
        std::lock_guard lock(gate);
        if(next!=requested){
            unsigned revoke=next.bad;
            auto minus=[&](const auto &a,const auto &b){
                for(auto &f:a)if(std::find(b.begin(),b.end(),f)==b.end())revoke|=1u<<f.locale;
            };
            minus(requested.files,next.files);
            minus(next.files,requested.files);
            ready.fetch_and(~revoke);
            requested=std::move(next);
            generation.fetch_add(1);
            SetEvent(event);
        }
    }
    return ready.load();
}catch(...){ready.store(0);return 0;}

struct Reader {
    Reader(){users.fetch_add(1);}
    ~Reader(){users.fetch_sub(1);}
};
static const Entry *lookup(const Catalog *db,unsigned loc,const char *path,const File *&file){
    if(!db || !path || loc>=std::size(ids) || !(ready.load() & db->mask &(1u<<loc)))return nullptr;
    char key[260];
    if(!canon(path,key) || tail(loc,key).empty())return nullptr;
    // Later archives override earlier ones, in the same order as the IWD list.
    for(auto it=db->banks.rbegin();it!=db->banks.rend();++it){
        auto &b=**it;
        if(b.file.locale!=loc || b.clips.empty())continue;
        auto p=std::lower_bound(b.clips.begin(),b.clips.end(),std::string_view(key),
            [](const Entry &a,std::string_view match){return a.key<match;});
        if(p!=b.clips.end() && p->key==key){
            file=&b.file;
            return &*p;
        }
    }
    return nullptr;
}
static int __cdecl has(unsigned loc,const char *path){
    if(loc>=std::size(ids) || !(ready.load()&(1u<<loc)))return 0;
    if(!path)return 1;
    Reader guard;
    const File *f=nullptr;
    return lookup(view.load(),loc,path,f)!=nullptr;
}
// Called by the existing stream I/O worker, never from the mixer. No shared
// ZIP cursors. Do not pass an unverified byte range back to the decoder.
static unsigned __cdecl stream(unsigned loc,const char *path,unsigned at,Byte *dst,unsigned cap){
    if(!dst || !cap)return 0;
    Reader guard;
    const File *file=nullptr;
    auto clip=lookup(view.load(),loc,path,file);
    if(!clip || at>=clip->length)return 0;
    Handle h(openRead(file->path));
    Stamp stamp;
    if(!identify(h,file->length,stamp) || stamp!=file->stamp ||
       !read(h,clip->offset+at,dst,(std::min)(clip->length-at,cap)))return 0;
    return clip->length;
}
static void stop(){
    if(thread){
        SetEvent(event);
        WaitForSingleObject(thread,INFINITE);
        CloseHandle(thread);
        thread=nullptr;
    }
    if(event){CloseHandle(event);event=nullptr;}
    ready.store(0);
}
}
