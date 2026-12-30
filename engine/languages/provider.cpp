// Language and content provider private to NEXO BO1.
// Reads only files local to the game. No network, registry or monitoring of
// unrelated directories. A published string lives until process termination.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <process.h>
#include <bcrypt.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <cstring>
#include <cwchar>
#include <memory>
#include <mutex>
#include <map>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>
#include "win32/bo1_locale_api.h"
#include "win32/bo1_addons.h"
#include "win32/bo1_language_file.h"
#include "windows_preference.h"

namespace {
using namespace std::literals;
struct LocaleMeta {const char *tag,*id,*language;};
struct Source {
    unsigned column;
    unsigned tier;
    const wchar_t *path;
    const char *package;
    unsigned count,bytes;
    unsigned char digest[32];
};
#include "bo1_text_manifest.h"
static_assert(std::size(locales)==14);
using Byte = unsigned char;
struct Handle {
    HANDLE value=INVALID_HANDLE_VALUE;
    explicit Handle(HANDLE h):value(h){}
    Handle(const Handle&)=delete;
    Handle& operator=(const Handle&)=delete;
    ~Handle(){if(value && value!=INVALID_HANDLE_VALUE)CloseHandle(value);}
    operator HANDLE()const{return value;}
};
struct Hash {
    BCRYPT_ALG_HANDLE alg=nullptr;
    BCRYPT_HASH_HANDLE hash=nullptr;
    Hash()=default;
    Hash(const Hash&)=delete;
    ~Hash(){
        if(hash)BCryptDestroyHash(hash);
        if(alg)BCryptCloseAlgorithmProvider(alg,0);
    }
    bool start(){
        return BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)>=0 &&
               BCryptCreateHash(alg,&hash,nullptr,0,nullptr,0,0)>=0;
    }
    bool consume(Byte *p,ULONG bytes){return BCryptHashData(hash,p,bytes,0)>=0;}
    bool matches(const Byte *expected){
        Byte out[32];
        return BCryptFinishHash(hash,out,sizeof out,0)>=0 && !memcmp(out,expected,sizeof out);
    }
};
static std::wstring gameDir(){
    std::array<wchar_t,MAX_PATH> path{};
    auto n=GetModuleFileNameW(nullptr,path.data(),DWORD(path.size()));
    if(!n || n>=path.size())return {};
    auto slash=wcsrchr(path.data(),L'\\');
    if(!slash)return {};
    *slash=0;
    return path.data();
}
static bool directory(const std::wstring &path){
    DWORD attr=GetFileAttributesW(path.c_str());
    return attr!=INVALID_FILE_ATTRIBUTES && (attr&FILE_ATTRIBUTE_DIRECTORY) &&
           !(attr&FILE_ATTRIBUTE_REPARSE_POINT);
}
static bool regular(HANDLE h,unsigned bytes){
    BY_HANDLE_FILE_INFORMATION info{};
    return h!=INVALID_HANDLE_VALUE && GetFileType(h)==FILE_TYPE_DISK &&
        GetFileInformationByHandle(h,&info) &&
        !(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)) &&
        !info.nFileSizeHigh && info.nFileSizeLow==bytes;
}
static HANDLE openRead(const std::wstring &name){
    return CreateFileW(name.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                       FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
}
// A handle may temporarily deny sharing without any directory notification
// when it is closed. Only retry I/O failures, never a mismatched digest.
static bool checkedRead(const std::wstring &name,const Source &file,std::string &raw,bool &retry){
    Handle h(openRead(name));
    if(h.value==INVALID_HANDLE_VALUE){
        const DWORD why=GetLastError();
        retry=retry || why==ERROR_SHARING_VIOLATION || why==ERROR_LOCK_VIOLATION ||
              why==ERROR_BUSY || why==ERROR_NOT_READY || why==ERROR_TOO_MANY_OPEN_FILES;
        return false;
    }
    if(!file.bytes || file.bytes>4*1024*1024 || !regular(h,file.bytes))return false;
    raw.resize(file.bytes);
    DWORD n=0;
    Hash hash;
    if(!ReadFile(h,raw.data(),file.bytes,&n,nullptr) || n!=file.bytes){
        retry=true;
        return false;
    }
    if(!hash.start() || !hash.consume(reinterpret_cast<Byte*>(raw.data()),n)){
        retry=true;
        return false;
    }
    return hash.matches(file.digest);
}

static bool quoted(std::string_view line,std::string_view keyword,std::string_view &view){
    if(!line.starts_with(keyword))return false;
    line.remove_prefix(keyword.size());
    if(line.size()<4 || !line.starts_with(" \"") || line.back()!='"')return false;
    view=line.substr(2,line.size()-3);
    return !view.empty();
}
static bool decode(std::string_view s,std::string &out){
    if(s.empty() || s.size()>16380 || s.find('\0')!=s.npos)return false;
    out.clear();
    for(size_t i=0;i<s.size();++i){
        char c=s[i];
        if(c=='\\'){
            if(++i==s.size())return false;
            switch(s[i]){
            case '\\':case '"':c=s[i];break;
            case 'n':c='\n';break;
            case 'r':c='\r';break;
            case 't':c='\t';break;
            case 'x':{
                if(i+2>=s.size())return false;
                unsigned val=0;
                const char *start=s.data()+i+1;
                auto r=std::from_chars(start,start+2,val,16);
                if(r.ec!=std::errc{} || r.ptr!=start+2 || !val || val>=32)return false;
                c=char(val);i+=2;break;
            }
            default:return false;
            }
        }
        out.push_back(c);
    }
    return !out.empty() && out.size()<=4095 &&
        MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,out.data(),int(out.size()),nullptr,0)>0;
}

// Compact arena, no string interning across untrusted pack reloads. Digest pinning
// makes each (column, identifier) immutable. Disabling or restoring one only
// changes a bit. A draw command may keep a pointer returned by a previous frame.
struct Dictionary {
    struct Pair {unsigned name,value;};
    std::vector<Pair> index;
    std::vector<char> data;
    unsigned put(const std::string &s){
        auto offset=unsigned(data.size());
        data.insert(data.end(),s.begin(),s.end());data.push_back(0);
        return offset;
    }
    bool parse(const Source &file,std::string_view input){
        const auto &locale=locales[file.column];
        auto line=[&]() -> std::string_view{
            auto end=input.find('\n');
            if(end==input.npos)return {};
            auto result=input.substr(0,end);
            input.remove_prefix(end+1);
            return result;
        };
        if(line()!="VERSION \"1\"" || line()!=std::string("FILENOTES \"NEXO BO1 | ")+
            locale.tag+" | "+locale.id+"\"")return false;
        std::string name,value;
        for(unsigned i=0;i<file.count;++i){
            std::string_view ref,raw;
            if(!quoted(line(),"REFERENCE",ref) || !quoted(line(),locale.language,raw) ||
               !decode(raw,value) || ref.size()>125)return false;
            if(file.tier==2 && !strcmp(file.package,"NEXO") && ref.starts_with("TXT_")){
                const auto *begin=ref.data()+4,*end=ref.data()+ref.size();
                unsigned number=0;
                auto n=std::from_chars(begin,end,number);
                if(n.ec!=std::errc{} || n.ptr!=end || number>=std::size(literals))return false;
                name=literals[number];
            }else{
                name=file.package;name+='_';name+=ref;
                if(name.size()>127 || name.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_~-")!=name.npos ||
                   (name.find("_VOX_")!=name.npos || name.starts_with("VIDSUBTITLES_") ||
                    name.starts_with("SUBTITLES_"))!=(file.tier==1))return false;
            }
            if(index.size()>=50000 || data.size()+name.size()+value.size()+2>6*1024*1024)return false;
            index.push_back({put(name),put(value)});
        }
        return line()=="ENDMARKER" && input.empty();
    }
    bool finish(){
        std::sort(index.begin(),index.end(),[this](auto a,auto b){
            return strcmp(data.data()+a.name,data.data()+b.name)<0;
        });
        for(size_t i=1;i<index.size();++i)
            if(!strcmp(data.data()+index[i-1].name,data.data()+index[i].name))return false;
        return !index.empty();
    }
    const char *find(const char *key)const{
        auto pos=std::lower_bound(index.begin(),index.end(),key,[this](auto entry,const char *id){
            return strcmp(data.data()+entry.name,id)<0;
        });
        return pos!=index.end() && !strcmp(data.data()+pos->name,key)?data.data()+pos->value:nullptr;
    }
};
// Single release/acquire snapshot. Low 14 bits are the interface,
// bits 16..29 the independently installed dialogue dictionaries.
static std::unique_ptr<Dictionary> dictionaries[3][std::size(locales)];
static std::atomic<unsigned> live{0};
static std::mutex update;
static HANDLE changes=INVALID_HANDLE_VALUE;
static bool initialized=false;
static unsigned __cdecl available(){return live.load(std::memory_order_acquire)&0x3fffu;}
static unsigned __cdecl subtitleMask(){return live.load(std::memory_order_acquire)>>16;}
static std::atomic<unsigned> extensionMask{0};
static unsigned __cdecl extensions(){return extensionMask.load(std::memory_order_acquire);}
static bool readLocale(const std::wstring &base,unsigned column,unsigned tier,bool &retry){
    const bool subtitle=tier==1;
    if(subtitle && column==0)return false;
    const char *name=locales[column].tag;
    auto dir=base+L"\\"+std::wstring(name,name+strlen(name));
    if(!directory(dir) || !directory(dir+(tier==2?L"\\extensions":subtitle?L"\\subtitles":L"\\localizedstrings")))return false;
    auto &slot=dictionaries[tier][column];
    auto next=slot?nullptr:std::make_unique<Dictionary>();
    unsigned expected=0,bytes=0;
    for(auto &file:files)if(column==file.column && tier==file.tier){expected+=file.count;bytes+=file.bytes;}
    if(!expected || expected>50000 || (subtitle && expected!=3766) || bytes>6*1024*1024)return false;
    if(next){next->data.reserve(bytes);next->index.reserve(expected);}
    std::string raw;
    for(const auto &file:files)if(column==file.column && tier==file.tier){
        if(!checkedRead(base+L"\\"+file.path,file,raw,retry) || (next && !next->parse(file,raw)))return false;
    }
    if(next){
        if(next->index.size()!=expected || !next->finish())return false;
        slot=std::move(next);
    }
    return true;
}
static unsigned __cdecl refresh(int force)try{
    std::lock_guard lock(update);
    // Directory notifications cover a complete tree. Avoid path queries
    // and re-opening the package on every draw. Periodically recheck the
    // watched directory itself in case it was renamed or replaced.
    static DWORD lastCheck=0,lastRetry=0,retryDelay=125;
    static unsigned pending=0; // column mask, guarded by update
    const DWORD now=GetTickCount();
    const bool due=pending && now-lastRetry>=retryDelay;
    if(!force && !due && initialized && changes!=INVALID_HANDLE_VALUE && now-lastCheck<2000 &&
       WaitForSingleObject(changes,0)==WAIT_TIMEOUT)return available();
    lastCheck=now;
    const std::wstring root=gameDir();
    const std::wstring privateDir=root+L"\\NexoBO1";
    const auto base=privateDir+L"\\Languages";
    if(root.empty() || !directory(privateDir) || !directory(base)){
        if(changes!=INVALID_HANDLE_VALUE)FindCloseChangeNotification(changes);
        changes=INVALID_HANDLE_VALUE;
        pending=0;
        live.store(0,std::memory_order_release);extensionMask.store(0,std::memory_order_release);initialized=false;return 0;
    }
    if(changes==INVALID_HANDLE_VALUE){
        changes=FindFirstChangeNotificationW(privateDir.c_str(),TRUE,
            FILE_NOTIFY_CHANGE_FILE_NAME|FILE_NOTIFY_CHANGE_DIR_NAME|FILE_NOTIFY_CHANGE_SIZE|FILE_NOTIFY_CHANGE_LAST_WRITE);
        force=1;
    }
    if(changes!=INVALID_HANDLE_VALUE && WaitForSingleObject(changes,0)!=WAIT_TIMEOUT){
        if(!FindNextChangeNotification(changes)){
            FindCloseChangeNotification(changes);changes=INVALID_HANDLE_VALUE;
        }
        force=1;
    }
    if(!force && initialized && !due)return available();
    // Reset only affected columns on a retry. A changed directory or
    // explicit verification always takes precedence and checks every file.
    const bool partial=!force && initialized;
    unsigned mask=partial?live.load(std::memory_order_acquire):0;
    unsigned extra=partial?extensions():0,again=0;
    for(unsigned i=0;i<std::size(locales);++i){
        const unsigned bit=1u<<i;
        if(partial && !(pending&bit))continue;
        extra&=~bit;
        mask&=~(bit|(bit<<16));
        bool retry=false;
        if(readLocale(base,i,2,retry)){
            extra|=1u<<i;
            if(!i || readLocale(base,i,0,retry))mask|=1u<<i;
        }
        if(readLocale(base,i,1,retry))mask|=1u<<(16+i);
        if(retry)again|=bit;
    }
    pending=again;
    lastRetry=GetTickCount();
    if(!partial || !again)retryDelay=125;
    else if(retryDelay<2000)retryDelay*=2;
    initialized=true;
    extensionMask.store(extra,std::memory_order_release);
    live.store(mask,std::memory_order_release);
    return mask&0x3fffu;
}catch(...){
    std::lock_guard lock(update);
    initialized=false;
    live.store(0,std::memory_order_release);extensionMask.store(0,std::memory_order_release);return 0;
}

static const char *__cdecl text(unsigned column,const char *name){
    if(!name || !*name || column>=std::size(locales))return nullptr;
    if(extensions()&(1u<<column))
        if(const char *v=dictionaries[2][column]->find(name))return v;
    return column && (available()&(1u<<column))?dictionaries[0][column]->find(name):nullptr;
}
static const char *__cdecl subtitle(unsigned column,const char *name){
    if(!name || !*name || column>=std::size(locales) || !(subtitleMask()&(1u<<column)))return nullptr;
    return dictionaries[1][column]->find(name);
}
static unsigned __cdecl readZone(const char *path,const char *id,Byte *dest,unsigned capacity)try{
    if(!path || !id || !*id || !dest || !capacity || capacity>8*1024*1024 || strlen(id)>127)return 0;
    std::vector<Byte> raw;
    if(!LanguageFile::read(path,raw,8*1024*1024) || raw.size()<16 ||
       memcmp(raw.data(),"IWffu100\xd9\x01\0\0",12))return 0;
    z_stream z{};
    z.next_in=raw.data()+12;
    z.avail_in=uInt(raw.size()-12);
    z.next_out=dest;
    z.avail_out=capacity;
    if(inflateInit(&z)!=Z_OK)return 0;
    const int status=inflate(&z,Z_FINISH);
    const auto n=z.total_out;
    const auto trailing=z.avail_in;
    if(inflateEnd(&z)!=Z_OK || status!=Z_STREAM_END || n<52)return 0;
    // T5 pads PC streams to 32 bytes. Accept an unpadded stream too,
    // but not appended data or the beginning of another compressed file.
    if(trailing && (trailing>31 || raw.size()%32 ||
        !std::all_of(raw.end()-trailing,raw.end(),[](Byte b){return !b;})))return 0;
    unsigned size=0;
    memcpy(&size,dest,sizeof size);
    if(size!=n-36)return 0;
    const auto marker=std::string("\xff\xff\xff\xfflocalized_")+id;
    size_t tail=n;
    while(tail && !dest[tail-1] && n-tail<16)--tail;
    return tail<n && tail>=marker.size() && !memcmp(dest+tail-marker.size(),marker.data(),marker.size())?n:0;
}catch(...){return 0;}

#include "localized_zone.inl"
}
#include "retail.inl"
namespace {

// Hash multi-gigabyte packs off the UI and render threads. Only this worker
// reads the game data. Reconciliation on the menu thread checks identities
// and revokes stale bits before scheduling work for a changed file.
#include "content_digests.h"
static_assert(std::size(digests)==std::size(NexoContent::files));
struct Stamp {
    DWORD volume=0,indexHi=0,indexLo=0;
    LONGLONG changed=0,written=0;
    unsigned length=0;
    int folder=-1;
    bool operator==(const Stamp &) const=default;
};
static bool identify(HANDLE file,unsigned length,Stamp &id){
    BY_HANDLE_FILE_INFORMATION stat{};
    FILE_BASIC_INFO times{};
    if(!regular(file,length) || !GetFileInformationByHandle(file,&stat))return false;
    if(!GetFileInformationByHandleEx(file,FileBasicInfo,&times,sizeof times)){
        // Some volumes only supply the basic Win32 timestamps. This is
        // metadata for cache invalidation, never the payload verification.
        const DWORD error=GetLastError();
        if(error!=ERROR_INVALID_FUNCTION && error!=ERROR_NOT_SUPPORTED &&
           error!=ERROR_INVALID_PARAMETER && error!=ERROR_CALL_NOT_IMPLEMENTED)return false;
        times.ChangeTime.QuadPart=0;
        times.LastWriteTime.LowPart=stat.ftLastWriteTime.dwLowDateTime;
        times.LastWriteTime.HighPart=stat.ftLastWriteTime.dwHighDateTime;
    }
    id={stat.dwVolumeSerialNumber,stat.nFileIndexHigh,stat.nFileIndexLow,
        times.ChangeTime.QuadPart,times.LastWriteTime.QuadPart,length};
    return true;
}
struct Task {
    Stamp stamp{};
    enum class State {absent,queued,running,valid,invalid,retry};
    State state=State::absent;
};
using State=Task::State;
static Task work[std::size(NexoContent::files)]{};
static std::atomic<bool> quit{false};
static std::mutex jobs;
static HANDLE wake=nullptr,worker=nullptr;
static DWORD checkedAt=0;
#include "content_ff.inl"
#include "content_iwd.inl"

// A stamp records the actual search location, not just the file's identity.
// Nonnegative slots always refer to a mounted fastfile language.
static constexpr int primaryFolder=-1,sharedIwdFolder=-2;
static std::wstring filePath(const std::wstring &root,size_t i,int folder){
    const auto *name=NexoContent::files[i].path;
    if(folder==primaryFolder)return root+L"\\"+std::wstring(name,name+strlen(name));
    const char *leaf=strrchr(name,'/')+1;
    if(folder==sharedIwdFolder)return root+L"\\main_shared\\"+std::wstring(leaf,leaf+strlen(leaf));
    const char *lang=Retail::folders[folder];
    return root+L"\\zone\\"+std::wstring(lang,lang+strlen(lang))+L"\\"+std::wstring(leaf,leaf+strlen(leaf));
}
static bool primaryMissing(const std::wstring &root,size_t i){
    const auto path=filePath(root,i,primaryFolder);
    if(GetFileAttributesW(path.c_str())!=INVALID_FILE_ATTRIBUTES)return false;
    const auto err=GetLastError();
    return err==ERROR_FILE_NOT_FOUND || err==ERROR_PATH_NOT_FOUND;
}
static bool probe(const std::wstring &root,size_t i,int mounted,Stamp &id){
    const auto &f=NexoContent::files[i];
    // DB_BuildOSPath_Unlocalized prefers common over the mounted language.
    // FS_AddSearchPath prefers main over main_shared. Never skip an unreadable
    // or damaged file at the first location to approve a different copy.
    const int folder=primaryMissing(root,i)?(f.map?mounted:sharedIwdFolder):primaryFolder;
    Handle h(openRead(filePath(root,i,folder)));
    LARGE_INTEGER size{};
    const unsigned limit=f.map?ContentFF::maxBytes(i):ContentIwd::maxBytes(i);
    if(!GetFileSizeEx(h,&size) || size.QuadPart<20 || size.QuadPart>limit ||
       !identify(h,unsigned(size.QuadPart),id))return false;
    id.folder=folder;
    return true;
}
static State verifyPayload(HANDLE h,size_t i,unsigned length,Byte *block){
    const auto &f=NexoContent::files[i];
    // Exact retail builds keep the sequential, compressed-file fast path.
    if(length==f.bytes){
        Hash hash;
        if(!hash.start())return State::retry;
        DWORD total=0;
        while(total<length){
            DWORD n=0;
            if(quit.load() || !ReadFile(h,block,(std::min)(DWORD(256*1024),length-total),&n,nullptr) ||
               !n || !hash.consume(block,n))return State::retry;
            total+=n;
        }
        if(hash.matches(digests[i]))return State::valid;
        if(!SetFilePointerEx(h,LARGE_INTEGER{},nullptr,FILE_BEGIN))return State::retry;
    }
    return f.map ? ContentFF::verify(h,i,length,block) : ContentIwd::verify(h,i,length,block);
}
static State scanFile(const std::wstring &root,size_t i,const Stamp &stamp,Byte *block)try{
    Handle h(openRead(filePath(root,i,stamp.folder)));
    auto stable=[&]{
        Stamp current;
        if(!identify(h,stamp.length,current))return false;
        current.folder=stamp.folder;
        return current==stamp && (stamp.folder==primaryFolder || primaryMissing(root,i));
    };
    if(!stable())return State::retry;
    State result=verifyPayload(h,i,stamp.length,block);
    // A transient read lock can disappear without a timestamp change.
    return stable()?result:State::retry;
}catch(...){return State::retry;}
static unsigned __stdcall verifyContent(void *)try{
    SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
    const std::wstring root=gameDir();
    auto data=std::make_unique<Byte[]>(256*1024);
    while(!quit.load() && WaitForSingleObject(wake,INFINITE)==WAIT_OBJECT_0){
        for(size_t i=0;i<std::size(work) && !quit.load();++i){
            Stamp stamp;
            {
                std::lock_guard lock(jobs);
                if(work[i].state!=State::queued)continue;
                stamp=work[i].stamp;
                work[i].state=State::running;
            }
            const State result=scanFile(root,i,stamp,data.get());
            {
                std::lock_guard lock(jobs);
                if(work[i].state==State::running && work[i].stamp==stamp)
                    work[i].state=result;
            }
        }
    }
    return 0;
}catch(...){return 1;}

static unsigned __cdecl maps(unsigned localized,int recheck,int mounted)try{
    // Single caller (T5 main thread). No game callbacks from verifyContent.
    if(quit.load())return 0;
    const auto root=gameDir();
    if(root.empty())return 0;
    if(!worker){
        if(!wake)wake=CreateEventW(nullptr,FALSE,FALSE,nullptr);
        if(!wake)return 0;
        worker=reinterpret_cast<HANDLE>(_beginthreadex(nullptr,0,verifyContent,nullptr,0,nullptr));
        if(!worker)return 0;
        recheck=1;
    }
    if(WaitForSingleObject(worker,0)!=WAIT_TIMEOUT)return 0;
    const DWORD now=GetTickCount();
    static unsigned requested=0;
    static int lastMounted=-1;
    if(unsigned(mounted)>=std::size(Retail::folders))return 0;
    if(mounted==4)mounted=3;
    if(recheck || requested!=localized || lastMounted!=mounted || now-checkedAt>2500){
        lastMounted=mounted;
        requested=localized;
        checkedAt=now;
        bool pending=false;
        for(size_t i=0;i<std::size(work);++i){
            // Skip fastfiles that only belong to the other game mode.
            // Cancel any obsolete work before it can publish a stale result.
            if(!(NexoContent::consumers(NexoContent::files[i])&localized)){
                std::lock_guard lock(jobs);
                work[i]={};
                continue;
            }
            Stamp current;
            const bool ok=probe(root,i,mounted,current);
            std::lock_guard lock(jobs);
            auto &item=work[i];
            if(!ok)item={};
            else if(item.state==State::absent || item.state==State::retry || item.stamp!=current ||
                    // A launch probe (2) compares identities without restarting a hash
                    // on basic-timestamp volumes. A change notification (1) invalidates it.
                    (recheck==1 && !current.changed && (item.state==State::valid || item.state==State::invalid))){
                item={current,State::queued};pending=true;
            }
        }
        if(pending)SetEvent(wake);
    }
    std::lock_guard lock(jobs);
    auto confirmed=[](const NexoContent::File &f){return work[&f-NexoContent::files].state==State::valid;};
    return NexoContent::Inventory{}.detect(confirmed,[localized](const char *name){
        for(unsigned i=0;i<std::size(NexoContent::maps);++i)
            if(!strcmp(name,NexoContent::maps[i].name))return !!(localized&(1u<<i));
        return false;
    });
}catch(...){return 0;}

#include "voice_bank.inl"

static void __cdecl shutdown(){
    quit.store(true);
    Speech::stop();
    if(worker){
        SetEvent(wake);
        WaitForSingleObject(worker,INFINITE);
        CloseHandle(worker);
        worker=nullptr;
    }
    if(wake){CloseHandle(wake);wake=nullptr;}
    if(changes!=INVALID_HANDLE_VALUE){FindCloseChangeNotification(changes);changes=INVALID_HANDLE_VALUE;}
}
// A pack omitted by the installer is different from a directory that
// exists but cannot be read. Check the leaf without following a junction.
enum class PackDir { Missing, Valid, Invalid };
static PackDir packDir(const std::wstring &dir){
    Handle h(CreateFileW(dir.c_str(),FILE_LIST_DIRECTORY|FILE_READ_ATTRIBUTES,
                         FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,
                         FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_BACKUP_SEMANTICS,nullptr));
    if(h==INVALID_HANDLE_VALUE)
        return GetLastError()==ERROR_FILE_NOT_FOUND?PackDir::Missing:PackDir::Invalid;
    BY_HANDLE_FILE_INFORMATION info{};
    if(!GetFileInformationByHandle(h,&info) || !(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)
       || (info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT))return PackDir::Invalid;
    return PackDir::Valid;
}
static int __cdecl verified()try{
    const unsigned ui=refresh(1);
    const unsigned sub=subtitleMask(),extra=extensions();
    if(!(ui&extra&1u))return 0;
    const auto root=gameDir();
    if(root.empty())return 0;
    const auto base=root+L"\\NexoBO1\\Languages\\";
    // Inspect the actual game only for a missing track that could be native.
    unsigned native=0;
    bool inspected=false;
    constexpr unsigned slot[]={0,19,1,3,5,14,16,15,9,8,17,10,11,18};
    static_assert(std::size(slot)==std::size(locales));
    for(unsigned column=0;column<std::size(slot);++column){
        const auto bit=1u<<column;
        const char *tag=locales[column].tag;
        const auto dir=base+std::wstring(tag,tag+strlen(tag));
        const PackDir locale=packDir(dir);
        if(locale==PackDir::Invalid)return 0;
        if(slot[column]<14 && column && (!(ui&bit) || !(sub&bit)) && !inspected){
            native=NexoRetail_v1(root.c_str());
            inspected=true;
        }
        const unsigned stock=slot[column]<14?1u<<slot[column]:0u;
        if(locale==PackDir::Missing){
            if(!column || (native&stock) || ((ui|sub|extra)&bit))return 0;
            continue;
        }
        if(!(extra&bit) || packDir(dir+L"\\extensions")!=PackDir::Valid)return 0;
        const auto textDir=packDir(dir+L"\\localizedstrings"),subDir=packDir(dir+L"\\subtitles");
        // A partial folder must fail verification even if the original
        // game can cover that track. English only has NEXO extensions.
        if(textDir!=((column && (ui&bit))?PackDir::Valid:PackDir::Missing) ||
           subDir!=((sub&bit)?PackDir::Valid:PackDir::Missing))return 0;
        if(!column)continue;
        if(!(ui&bit) && !(native&stock))return 0;
        // A native UI gets extensions even when the user didn't select
        // the translation. An installed translated UI needs its captions.
        if((ui&bit) && !(sub&bit) && !(native&(stock<<16)))return 0;
    }
    return 1;
}catch(...){return 0;}
static const NexoLocale::Provider table={NexoLocale::version,sizeof(NexoLocale::Provider),
    packId,refresh,available,extensions,text,subtitleMask,subtitle,readZone,LocalizedZone::visit,Retail::inspect,maps,Speech::poll,Speech::has,Speech::stream,verified,shutdown,WindowsPreference::preferred};
}
extern "C" __declspec(dllexport) const NexoLocale::Provider *__cdecl NexoLanguages_v1(std::uint32_t abi){
    return abi==NexoLocale::version?&table:nullptr;
}
