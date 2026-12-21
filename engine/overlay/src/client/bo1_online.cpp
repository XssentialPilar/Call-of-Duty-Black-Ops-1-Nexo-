// Public directory only. T5 authentication, game sessions and game invites belong
// to the installed Plutonium client. Never pass server strings to a command shell.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "bo1_online.h"
#include <windows.h>
#ifndef SECURITY_WIN32
#define SECURITY_WIN32
#endif
#include <security.h>
#include <schannel.h>
#include <winhttp.h>
#include <shellapi.h>
#include <algorithm>
#include <map>
#include <memory>
#include <atomic>
#include <utility>
#include <tracy/import/src/json.hpp>
#pragma comment(lib,"winhttp.lib")
#pragma comment(lib,"shell32.lib")
namespace NexoOnline {
namespace {
using Json=nlohmann::json;
#ifdef KISAK_SP
constexpr char game[]="t5sp";
constexpr wchar_t uri[]=L"plutonium://play/t5sp";
#else
constexpr char game[]="t5mp";
constexpr wchar_t uri[]=L"plutonium://play/t5mp";
#endif
constexpr size_t maxSize=4*1024*1024, maxForum=1024*1024;
constexpr unsigned maxPages=16;
constexpr DWORD tls12=WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
constexpr DWORD tls13=WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
constexpr DWORD anonymous=WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_AUTHENTICATION;
struct Handle {
    HINTERNET h;
    ~Handle(){ if(h)WinHttpCloseHandle(h); }
};
struct HttpInfo {
    DWORD status=0,protocol=0;
};
#ifdef NEXO_ONLINE_QA
// Read only after poll() has acquired the completed work item.
static HttpInfo directoryInfo;
#endif
static bool option(HINTERNET h,DWORD id,DWORD value){
    return WinHttpSetOption(h,id,&value,sizeof value)!=FALSE;
}
static bool unsupported(DWORD error){
    return error==ERROR_WINHTTP_INVALID_OPTION || error==ERROR_NOT_SUPPORTED;
}
template<class SetProtocols>
static bool setProtocols(SetProtocols set){
    // One negotiation, never retry after a network or certificate failure.
    // Only a local rejection of the 1.3 flag permits the older 1.2-only mask.
    const DWORD error=set(tls12|tls13);
    if(!error)return true;
    return (error==ERROR_INVALID_PARAMETER || error==ERROR_NOT_SUPPORTED)
        && set(tls12)==ERROR_SUCCESS;
}
static bool secureSession(HINTERNET session){
    if(!setProtocols([&](DWORD mask)->DWORD{
        return option(session,WINHTTP_OPTION_SECURE_PROTOCOLS,mask)?ERROR_SUCCESS:GetLastError();
    }))return false;
    // Older WinHTTP versions lack this option. The explicit TLS mask is still
    // mandatory on those systems and cannot enable TLS 1.0 or 1.1.
    if(!option(session,WINHTTP_OPTION_DISABLE_SECURE_PROTOCOL_FALLBACK,TRUE) &&
       !unsupported(GetLastError()))return false;
    return WinHttpSetTimeouts(session,4000,4000,4000,6000)!=FALSE;
}
static bool requestPolicy(HINTERNET request){
    // No security exceptions. Leave certificate chain, name, usage and time
    // checks to Schannel and request revocation checks as well.
    return option(request,WINHTTP_OPTION_AUTOLOGON_POLICY,WINHTTP_AUTOLOGON_SECURITY_LEVEL_HIGH)
        && option(request,WINHTTP_OPTION_DISABLE_FEATURE,anonymous)
        && option(request,WINHTTP_OPTION_REDIRECT_POLICY,WINHTTP_OPTION_REDIRECT_POLICY_NEVER)
        && option(request,WINHTTP_OPTION_ENABLE_FEATURE,WINHTTP_ENABLE_SSL_REVOCATION)
        && option(request,WINHTTP_OPTION_MAX_RESPONSE_HEADER_SIZE,32*1024)
        && WinHttpSetOption(request,WINHTTP_OPTION_CLIENT_CERT_CONTEXT,WINHTTP_NO_CLIENT_CERT_CONTEXT,0);
}
static bool checkProtocol(HINTERNET request,HttpInfo &info){
    WINHTTP_SECURITY_INFO tls{};
    DWORD len=sizeof tls;
    if(!WinHttpQueryOption(request,WINHTTP_OPTION_SECURITY_INFO,&tls,&len))
        return unsupported(GetLastError()); // Before Windows 10 2004, rely on the explicit mask.
    if(len!=sizeof tls)return false;
    info.protocol=tls.ConnectionInfo.dwProtocol;
    return info.protocol==SP_PROT_TLS1_2_CLIENT || info.protocol==SP_PROT_TLS1_3_CLIENT;
}
static bool jsonType(const wchar_t *value){
    constexpr wchar_t mime[]=L"application/json";
    if(!value)return false;
    while(*value==L' ' || *value==L'\t')++value;
    if(_wcsnicmp(value,mime,_countof(mime)-1)!=0)return false;
    value+=_countof(mime)-1;
    while(*value==L' ' || *value==L'\t')++value;
    return !*value || *value==L';';
}
static bool contentLength(const wchar_t *value,size_t limit,size_t &bytes){
    if(!value || !*value)return false;
    size_t n=0;
    for(;*value;++value){
        if(*value<L'0' || *value>L'9')return false;
        const size_t digit=size_t(*value-L'0');
        if(digit>limit || n>(limit-digit)/10)return false;
        n=n*10+digit;
    }
    bytes=n;
    return n!=0;
}
static Json parseBody(const std::string &data,size_t limit){
    // Bound depth before constructing a DOM. A parse callback that discards
    // a subtree still makes the JSON parser walk it and could accept a partial page.
    if(data.empty() || data.size()>limit)return {};
    unsigned depth=0,separators=0;
    bool quoted=false,escape=false;
    for(unsigned char c:data){
        if(!c)return {};
        if(quoted){
            if(escape)escape=false;
            else if(c=='\\')escape=true;
            else if(c=='"')quoted=false;
        }else if(c=='"')quoted=true;
        else if(c=='[' || c=='{'){if(++depth>16)return {};}
        else if(c==']' || c=='}'){if(!depth)return {};--depth;}
        else if(c==',' && ++separators>200000)return {};
    }
    if(depth || quoted)return {};
    auto j=Json::parse(data,nullptr,false);
    return j.is_discarded()?Json{}:std::move(j);
}
static Json get(const wchar_t *domain,const wchar_t *path,size_t limit,HttpInfo &info){
    info={};
    const DWORD start=GetTickCount();
    // No PAC, automatic logon, client identity, cookies or bearer tokens.
    Handle session{WinHttpOpen(L"Nexo-BO1/1.2.8",WINHTTP_ACCESS_TYPE_NO_PROXY,
                                WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0)};
    if(!session.h || !secureSession(session.h))return {};
    Handle site{WinHttpConnect(session.h,domain,INTERNET_DEFAULT_HTTPS_PORT,0)};
    if(!site.h)return {};
    Handle request{WinHttpOpenRequest(site.h,L"GET",path,nullptr,nullptr,nullptr,
                                       WINHTTP_FLAG_SECURE|WINHTTP_FLAG_REFRESH)};
    if(!request.h || !requestPolicy(request.h) ||
       !WinHttpSendRequest(request.h,L"Accept: application/json\r\nAccept-Encoding: identity\r\n",
                           DWORD(-1),nullptr,0,0,0) ||
       !WinHttpReceiveResponse(request.h,nullptr) || !checkProtocol(request.h,info))return {};
    DWORD len=sizeof info.status;
    if(!WinHttpQueryHeaders(request.h,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
        nullptr,&info.status,&len,nullptr) || info.status!=200 || GetTickCount()-start>12000)return {};
    wchar_t mime[128]{};
    len=sizeof mime;
    if(!WinHttpQueryHeaders(request.h,WINHTTP_QUERY_CONTENT_TYPE,nullptr,mime,&len,nullptr) ||
       !jsonType(mime))return {};
    wchar_t content[32]{};
    len=sizeof content;
    size_t expected=0;
    if(WinHttpQueryHeaders(request.h,WINHTTP_QUERY_CONTENT_LENGTH,nullptr,content,&len,nullptr)){
        if(!contentLength(content,limit,expected))return {};
    }else if(GetLastError()!=ERROR_WINHTTP_HEADER_NOT_FOUND)return {};
    std::string data;
    if(expected)data.reserve(expected);
    for(;;){
        char chunk[16384];DWORD count=0;
        if(!WinHttpReadData(request.h,chunk,sizeof chunk,&count) || count>limit-data.size() ||
           GetTickCount()-start>12000)return {};
        if(!count)break;
        data.append(chunk,count);
    }
    if(expected && data.size()!=expected)return {};
    return parseBody(data,limit);
}
static std::string clean(const Json &row,const char *field,size_t cap){
    auto it=row.find(field);
    if(it==row.end() || !it->is_string())return {};
    const auto &s=it->get_ref<const std::string&>();
    std::string out;
    // Strip game color markers and binary material escapes before UI_DrawText.
    for(size_t i=0;i<s.size() && out.size()<cap;){
        const unsigned char c=s[i++];
        if(c=='^'){if(i<s.size() && s[i]>='0' && s[i]<='9')++i;continue;}
        if(c<32 || c==127)continue;
        if(c==' ' && (out.empty() || out.back()==' '))continue;
        if(c<128){out.push_back(char(c));continue;}
        const unsigned extra=c>=240?3:c>=224?2:1;
        if(i+extra>s.size() || out.size()+1+extra>cap)break;
        out.append(s,i-1,extra+1);i+=extra;
    }
    while(!out.empty() && out.back()==' ')out.pop_back();
    return out;
}
static unsigned number(const Json &value,const char *key,unsigned maximum){
    auto it=value.find(key);
    if(it==value.end() || !it->is_number_unsigned())return 0;
    auto n=it->get<uint64_t>();
    return n<=maximum?unsigned(n):0;
}
using Users=std::map<unsigned,std::string>;
static bool validSlug(const std::string &slug){
    return !slug.empty() && slug.size()<=40 &&
        slug.find_first_not_of("0123456789abcdefghijklmnopqrstuvwxyz-_")==std::string::npos;
}
static bool readPage(const Json &j,const std::string &slug,const char *group,unsigned page,
                     unsigned &pages,Users &out){
    if(!j.is_object() || !page || page>maxPages)return false;
    if(j.contains("userslug") && j.at("userslug")!=slug)return false;
    // NodeBB's account/following and account/followers controllers both
    // return payload.users. The property named "following" may be a bool.
    if(!j.contains("users") || !j.at("users").is_array())return false;
    const auto &users=j.at("users");
    if(users.size()>100)return false;
    if(!j.contains("pagination") || !j.at("pagination").is_object())return false;
    const auto &pagination=j.at("pagination");
    const unsigned count=number(pagination,"pageCount",maxPages);
    if(!count || page>count || (pages && count!=pages) ||
       number(pagination,"currentPage",maxPages)!=page)return false;
    const char *countKey=!std::strcmp(group,"following")?"followingCount":"followerCount";
    if(users.empty() && (count>1 || (j.contains(countKey) && j.at(countKey)!=0)))return false;
    pages=count;
    for(const auto &entry:users){
        if(!entry.is_object())return false;
        const unsigned id=number(entry,"uid",0x7fffffffU);
        auto name=clean(entry,"username",64);
        if(!id || name.empty() || !out.emplace(id,std::move(name)).second)return false;
    }
    return true;
}
static Json publicPage(const std::string &slug,const char *group,unsigned page,HttpInfo &info){
    if(!validSlug(slug) || !page || page>maxPages || !group ||
       (std::strcmp(group,"following") && std::strcmp(group,"followers")))return {};
    const std::string url="/api/user/"+slug+"/"+group+"?page="+std::to_string(page);
    return get(L"forum.plutonium.pw",std::wstring(url.begin(),url.end()).c_str(),maxForum,info);
}
static bool publicList(const std::string &slug,const char *group,Users &out,DWORD start){
    unsigned pages=0;
    Users users;
    for(unsigned page=1;page<=maxPages;++page){
        if(GetTickCount()-start>=18000)return false;
        HttpInfo info;
        const auto j=publicPage(slug,group,page,info);
        if(GetTickCount()-start>=18000 || !readPage(j,slug,group,page,pages,users))return false;
        if(page==pages){out.swap(users);return true;}
    }
    return false;
}
static void parseDirectory(const Json &directory,Results &out,Users &playing){
    if(!directory.is_array())return;
    out.valid=true;
    for(const auto &s:directory){
        if(!s.is_object() || !s.contains("players") || !s.at("players").is_array())continue;
        const std::string mode=clean(s,"game",12);
        if(mode!="t5sp" && mode!="t5mp")continue;
        const auto &players=s.at("players");
        unsigned cap=number(s,"maxplayers",128);
        if(!cap || players.size()>128 || !s.contains("password") || !s.at("password").is_boolean())continue;
        for(auto &p:players){
            auto id=number(p,"id",0x7fffffffU);
            if(id)playing[id]=mode=="t5sp"?"T5 ZM":"T5 MP";
        }
        if(mode!=game || out.servers.size()>=2048)continue;
        Row r{clean(s,"hostname",96),clean(s,"map",48),clean(s,"gametype",20),
              int(players.size()),int(cap),s.at("password").get<bool>()};
        if(!r.name.empty() && !r.map.empty())out.servers.push_back(std::move(r));
    }
    std::stable_sort(out.servers.begin(),out.servers.end(),[](const Row &a,const Row &b){
        const int x=(a.players<a.capacity?4:0)+(a.players?2:0)+!a.locked;
        const int y=(b.players<b.capacity?4:0)+(b.players?2:0)+!b.locked;
        if(x!=y)return x>y;
        if(a.players!=b.players)return a.players>b.players;
        return a.name<b.name;
    });
}
static void mutual(const Users &following,const Users &followers,const Users &playing,Results &out){
    for(auto &[uid,name]:following)if(followers.count(uid)){
        auto m=playing.find(uid);
        out.friends.push_back({name,m==playing.end()?"":m->second});
    }
    std::stable_sort(out.friends.begin(),out.friends.end(),[](const Friend &a,const Friend &b){
        if(a.game.empty()!=b.game.empty())return b.game.empty();
        return a.name<b.name;
    });
    out.friendsValid=true;
}
struct Task { HMODULE module{};Results output; };
std::atomic<Task*> completed{};
std::atomic<bool> busy{};
void CALLBACK run(PTP_CALLBACK_INSTANCE instance,void *context){
    Task *task=static_cast<Task*>(context);
    FreeLibraryWhenCallbackReturns(instance,task->module);
    Results &result=task->output;
    try{
        Users playing;
#ifndef NEXO_ONLINE_QA
        HttpInfo directoryInfo;
#endif
        parseDirectory(get(L"plutonium.pw",L"/api/servers",maxSize,directoryInfo),result,playing);
        result.stamp=GetTickCount();
        if(!result.profile.empty()){
            Users following,followers;
            if(publicList(result.profile,"following",following,result.stamp) &&
               publicList(result.profile,"followers",followers,result.stamp))
                mutual(following,followers,playing,result);
        }
    }catch(...){ result.friendsValid=false; }
    completed.store(task,std::memory_order_release);
}
}
bool pending(){return busy.load();}
bool poll(Results &out){
    std::unique_ptr<Task> work(completed.exchange(nullptr,std::memory_order_acquire));
    if(!work)return false;
    out=std::move(work->output);
    busy.store(false);
    return true;
}
bool refresh(const char *profile){
    std::string slug=profile?profile:"";
    if(!slug.empty() && !validSlug(slug))return false;
    auto task=std::make_unique<Task>();
    task->output.profile=slug;
    if(busy.exchange(true))return false;
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,reinterpret_cast<LPCWSTR>(&run),&task->module)){
        busy.store(false);return false;
    }
    auto *raw=task.release();
    if(TrySubmitThreadpoolCallback(run,raw,nullptr))return true;
    FreeLibrary(raw->module);delete raw;busy.store(false);return false;
}
bool launch(){
    SHELLEXECUTEINFOW info{sizeof info};
    info.fMask=SEE_MASK_FLAG_NO_UI|SEE_MASK_NOASYNC;
    info.lpVerb=L"open";info.lpFile=uri;info.nShow=SW_SHOWNORMAL;
    return ShellExecuteExW(&info)!=FALSE;
}
bool setup(){
    return INT_PTR(ShellExecuteW(nullptr,L"open",L"https://plutonium.pw/docs/server/t5/setting-up-a-server/",nullptr,nullptr,SW_SHOWNORMAL))>32;
}
bool copyName(const char *name){
    wchar_t data[128]{};
    const auto len=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,name,-1,data,128);
    if(!len)return false;
    HGLOBAL block=GlobalAlloc(GMEM_MOVEABLE,len*sizeof(wchar_t));
    if(!block)return false;
    auto *ptr=GlobalLock(block);
    if(!ptr){GlobalFree(block);return false;}
    std::memcpy(ptr,data,len*sizeof(wchar_t));
    GlobalUnlock(block);
    HWND wnd=GetActiveWindow();
    bool ok=false;
    if(wnd && OpenClipboard(wnd)){
        ok=EmptyClipboard() && SetClipboardData(CF_UNICODETEXT,block)!=nullptr;
        CloseClipboard();
    }
    if(!ok)GlobalFree(block);
    return ok;
}
}
