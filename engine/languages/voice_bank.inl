// T5 stores streaming speech in ZIP_STORED members, with a 2096-byte
// snd_asset header rather than a RIFF header. Index on a low priority thread.
// Never remount fs_searchpaths while another thread may be walking it.
namespace Speech {
constexpr std::string_view ids[]={
    "english","french","frenchcan","german","austrian","italian","spanish","british",
    "russian","polish","korean","japanese","czech","fulljap"
};
// Coverage is based on normalized, distinct clip paths across archives. A
// numbered IWD isn't a unit of content: one archive may patch another DLC,
// and a repack may split the same cast across several archives.
constexpr std::string_view families[]={
    "dds/","vox/mp/","vox/mpl/cub/","vox/mpl/ops/","vox/mpl/nva/",
    "vox/mpl/op4/","vox/mpl/rus/","vox/mpl/sog/","vox/scripted/cuba/",
    "vox/scripted/vorkuta/","vox/scripted/pentagon/","vox/scripted/fullahead/",
    "vox/scripted/flashpoint/","vox/scripted/khe_sanh/","vox/scripted/hue_city/",
    "vox/scripted/kowloon/","vox/scripted/river/","vox/scripted/creek_1/",
    "vox/scripted/wmd_sr71/","vox/scripted/wmd/","vox/scripted/pow/",
    "vox/scripted/rebirth/","vox/scripted/int_escape/","vox/scripted/underwaterbase/"
};
constexpr std::string_view scenarios[]={
    "vox/scripted/zombie_pentagon/","vox/scripted/zombie_theater/",
    "vox/scripted/zombie_cosmodrome/","vox/scripted/zombie_coast/",
    "vox/scripted/zombie_temple/","vox/scripted/zombie_moon/",
    "vox/scripted/wawzmb/zombie_derriese/","vox/scripted/wawzmb/zombie_shino/",
    "vox/scripted/wawzmb/"
};
using Keys=std::vector<std::string_view>;
static bool covered(const Keys &keys,std::string_view prefix,size_t minimum=32){
    // The base cast has hundreds of cues per player. The classic DLC
    // contributes only 4-9 fixes per Theater player, never the base voices.
    auto it=std::lower_bound(keys.begin(),keys.end(),prefix);
    return size_t(keys.end()-it)>=minimum && it[minimum-1].starts_with(prefix);
}
static unsigned voices(Keys &keys){
    std::sort(keys.begin(),keys.end());
    keys.erase(std::unique(keys.begin(),keys.end()),keys.end());
    for(auto group:families)if(!covered(keys,group))return 0;
    unsigned scenes=0;
    for(unsigned i=0;i<std::size(scenarios);++i){
        const std::string scene(scenarios[i]);
        bool complete=true;
        for(char player='0';player<='3';++player)
            if(!covered(keys,scene+"plr"+player+"/")){complete=false;break;}
        // Moon spans three retail banks; its last part has the radios
        // and the end of player 4, even when all other cast IDs exist.
        if(scene=="vox/scripted/zombie_moon/" &&
           (!covered(keys,scene+"plr4/") || !covered(keys,scene+"radios/",1)
            || !covered(keys,scene+"xcomp/",1)))complete=false;
        if(complete)scenes|=1u<<i;
    }
    return (scenes&3u)==3u?scenes:0;
}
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
    int revision=0;
};
struct Catalog {
    std::vector<std::shared_ptr<const Bank>> banks;
    unsigned mask=0,scenes[std::size(ids)]{};
};
struct Request {
    std::vector<File> files;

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
    if(*num==L'_')++num;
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
    // Walk only the native search roots. A higher priority archive shadows
    // a same-name copy even while it is still being written or is corrupt.
    std::set<std::wstring> seen;
    auto add=[&](const std::wstring &dir,unsigned expected){
        WIN32_FIND_DATAW data{};
        struct Find {
            HANDLE h;
            ~Find(){if(h!=INVALID_HANDLE_VALUE)FindClose(h);}
        } find{FindFirstFileW((dir+L"\\localized_*.iwd").c_str(),&data)};
        if(find.h==INVALID_HANDLE_VALUE)
            return GetLastError()==ERROR_FILE_NOT_FOUND || GetLastError()==ERROR_PATH_NOT_FOUND;
        size_t first=result.files.size();
        do{
            const unsigned locale=id(data.cFileName);
            if(locale>=std::size(ids) || (expected!=~0u && locale!=expected))continue;
            std::wstring leaf(data.cFileName);
            for(auto &c:leaf)if(c>=L'A' && c<=L'Z')c+=32;
            if(!seen.insert(leaf).second)continue;
            if(seen.size()>512)return false;
            if(data.nFileSizeHigh || data.nFileSizeLow<22 ||
               data.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))continue;
            File file{dir+L"\\"+data.cFileName,locale,data.nFileSizeLow};
            Handle stream(openRead(file.path));
            if(identify(stream,file.length,file.stamp))result.files.push_back(std::move(file));
        }while(FindNextFileW(find.h,&data));
        if(GetLastError()!=ERROR_NO_MORE_FILES)return false;
        std::sort(result.files.begin()+first,result.files.end(),[](auto &a,auto &b){
            return _wcsicmp(a.path.c_str(),b.path.c_str())>0;
        });
        return true;
    };
    for(auto folder:{L"\\main",L"\\main_shared"}){
        const auto base=root+folder;
        if(!directory(base))continue;
        if(!add(base,~0u))return {};
        for(unsigned i=0;i<std::size(ids);++i){
            const auto dir=base+L"\\"+std::wstring(ids[i].begin(),ids[i].end());
            if(directory(dir) && !add(dir,i))return {};
        }
    }
    std::reverse(result.files.begin(),result.files.end());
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
static std::atomic<unsigned> ready{0},generation{0},faults{0};
static bool verify(Bank &bank,Byte *scratch,unsigned ticket,bool &retry){
    auto read=[&](HANDLE file,unsigned offset,Byte *dst,unsigned n){
        if(Speech::read(file,offset,dst,n))return true;
        retry=true;
        return false;
    };
    const File &file=bank.file;
    Handle h(openRead(file.path));
    Stamp stamp;
    if(!identify(h,file.length,stamp) || stamp!=file.stamp){retry=true;return false;}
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
        if(quit.load() || ticket!=generation.load() || size-pos<46)return false;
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
            if(quit.load() || ticket!=generation.load() || !read(h,unsigned(offset)+chunk,scratch,count) ||
               (!chunk && !packet(scratch,bytes)))return false;
            checksum=crc32(checksum,scratch,count);
            chunk+=count;
        }
        if(checksum!=get32(c+16))return false;
        bank.clips.push_back({key,unsigned(offset),bytes});
    }
    std::sort(bank.clips.begin(),bank.clips.end(),[](auto &a,auto &b){return a.key<b.key;});
    if(!identify(h,file.length,stamp) || stamp!=file.stamp){retry=true;return false;}
    return pos==size;
}

static std::mutex gate;
static Request requested;
static std::atomic<unsigned> users{0};
static std::atomic<const Catalog*> view{nullptr};
static std::unique_ptr<Catalog> current;
static std::vector<std::unique_ptr<Catalog>> pending;
static bool retryPending=false;
static unsigned refreshBanks=0;
static HANDLE event=nullptr,thread=nullptr;
static DWORD checked=0;
static unsigned __stdcall run(void*)try{
    SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
    auto data=std::make_unique<Byte[]>(256*1024);
    int nextRevision=0;
    while(!quit.load() && WaitForSingleObject(event,INFINITE)==WAIT_OBJECT_0){
        Request next;
        unsigned ticket,refresh;
        {
            std::lock_guard lock(gate);
            next=requested;
            ticket=generation.load();
            refresh=refreshBanks;
        }
        auto built=std::make_unique<Catalog>();
        Keys groups[std::size(ids)];
        bool again=false;
        auto &items=built->banks;
        size_t total=0;
        for(const auto &file:next.files){
            if(quit.load() || ticket!=generation.load())break;
            const unsigned loc=file.locale;
            std::shared_ptr<const Bank> bank;
            if(current && !(refresh&(1u<<loc)))for(const auto &b:current->banks)
                if(b->file==file){bank=b;break;}
            if(!bank){
                auto readBank=std::make_shared<Bank>();
                readBank->file=file;
                bool retry=false;
                if(!verify(*readBank,data.get(),ticket,retry)){
                    if(retry){again=true;continue;}
                    // Cache structural failures by file identity, without
                    // publishing any of that bank's partially read entries.
                    std::vector<Entry>().swap(readBank->clips);
                }
                if(nextRevision==0x7fffffff)nextRevision=0;
                readBank->revision=++nextRevision;
                bank=std::move(readBank);
            }
            if((total+=bank->clips.size())>450000){items.clear();break;}
            for(auto &clip:bank->clips)groups[loc].push_back(tail(loc,clip.key));
            items.push_back(std::move(bank));
        }
        if(total<=450000)for(unsigned i=0;i<std::size(ids);++i){
            built->scenes[i]=voices(groups[i]);
            if(built->scenes[i])built->mask|=1u<<i;
        }
        std::lock_guard lock(gate);
        if(ticket!=generation.load() || quit.load())continue;
        refreshBanks=0;
        retryPending=again;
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
        const auto failed=faults.exchange(0);
        if(next!=requested || retryPending || failed){
            refreshBanks|=failed;
            retryPending=false;
            unsigned revoke=failed;
            for(const auto &file:requested.files)
                if(std::find(next.files.begin(),next.files.end(),file)==next.files.end())
                    revoke|=1u<<file.locale;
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
static const Entry *lookup(const Catalog *db,unsigned loc,const char *path,const Bank *&bank){
    if(!db || !path || loc>=std::size(ids) || !(ready.load() & db->mask &(1u<<loc)))return nullptr;
    char key[260];
    if(!canon(path,key))return nullptr;
    const auto suffix=tail(loc,key);
    if(suffix.empty())return nullptr;
    // Most specific prefix wins (Shi No Numa and Der Riese precede
    // the shared WaW bank). Never redirect half a scenario to another dub.
    for(unsigned i=0;i<std::size(scenarios);++i)if(suffix.starts_with(scenarios[i])){
        if(!(db->scenes[loc]&(1u<<i)))return nullptr;
        break;
    }
    // Later archives override earlier ones, in the same order as the IWD list.
    for(auto it=db->banks.rbegin();it!=db->banks.rend();++it){
        auto &b=**it;
        if(b.file.locale!=loc || b.clips.empty())continue;
        auto p=std::lower_bound(b.clips.begin(),b.clips.end(),std::string_view(key),
            [](const Entry &a,std::string_view match){return a.key<match;});
        if(p!=b.clips.end() && p->key==key){
            bank=&b;
            return &*p;
        }
    }
    return nullptr;
}
static int __cdecl has(unsigned loc,const char *path){
    if(loc>=std::size(ids) || !(ready.load()&(1u<<loc)))return 0;
    if(!path)return 1;
    Reader guard;
    const Bank *bank=nullptr;
    return lookup(view.load(),loc,path,bank)?bank->revision:0;
}
// Called by the existing stream I/O worker, never from the mixer. No shared
// ZIP cursors. Do not pass an unverified byte range back to the decoder.
static unsigned __cdecl stream(unsigned loc,const char *path,unsigned at,Byte *dst,unsigned cap){
    if(!dst || !cap)return 0;
    Reader guard;
    const Bank *bank=nullptr;
    auto clip=lookup(view.load(),loc,path,bank);
    if(!clip || at>=clip->length)return 0;
    const File *file=&bank->file;
    Handle h(openRead(file->path));
    Stamp stamp;
    if(!identify(h,file->length,stamp) || stamp!=file->stamp ||
       !read(h,clip->offset+at,dst,(std::min)(clip->length-at,cap))){
        faults.fetch_or(1u<<loc);
        return 0;
    }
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
