// Win32 test. Public GETs are opt-in. No client launch, names or body logging.
#ifdef NDEBUG
#undef NDEBUG
#endif
#define NEXO_ONLINE_QA
#include "../../engine/overlay/src/client/bo1_online.cpp"
#include <cassert>
#include <cstdio>
#pragma comment(lib,"user32.lib")
using namespace NexoOnline;

static void policyTests(){
    static_assert((anonymous&WINHTTP_DISABLE_COOKIES) && (anonymous&WINHTTP_DISABLE_REDIRECTS) &&
                  (anonymous&WINHTTP_DISABLE_AUTHENTICATION));
    static_assert(tls12==SP_PROT_TLS1_2_CLIENT && tls13==SP_PROT_TLS1_3_CLIENT);
    unsigned attempts=0;
    assert(setProtocols([&](DWORD mask)->DWORD{
        ++attempts;assert(mask==(tls12|tls13));return ERROR_SUCCESS;
    }) && attempts==1);
    attempts=0;
    assert(setProtocols([&](DWORD mask)->DWORD{
        if(!attempts++){assert(mask==(tls12|tls13));return ERROR_INVALID_PARAMETER;}
        assert(mask==tls12);return ERROR_SUCCESS;
    }) && attempts==2);
    attempts=0;
    assert(!setProtocols([&](DWORD mask)->DWORD{
        ++attempts;assert(mask==(tls12|tls13));return ERROR_WINHTTP_SECURE_FAILURE;
    }) && attempts==1);
    attempts=0;
    assert(!setProtocols([&](DWORD mask)->DWORD{
        assert(mask==(attempts?tls12:tls12|tls13));++attempts;return ERROR_NOT_SUPPORTED;
    }) && attempts==2);
    size_t n=0;
    assert(contentLength(L"4194304",maxSize,n) && n==maxSize);
    for(auto p:{L"",L"-1",L"0",L"4194305",L"123456789012345678901234",L"1, 2",L"4KB"})
        assert(!contentLength(p,maxSize,n));
    assert(jsonType(L"application/json; charset=utf-8") && jsonType(L" APPLICATION/JSON "));
    assert(!jsonType(L"text/html") && !jsonType(L"application/jsonp") && !jsonType(nullptr));
    assert(parseBody(R"({"items":["[[[","{}"]})",128).is_object());
    assert(parseBody("[",128).is_null() && parseBody("[1,2]",4).is_null());
    assert(parseBody(std::string(17,'[')+std::string(17,']'),80).is_null());
    assert(parseBody(std::string("[]\0",3),8).is_null());
    std::puts("PASS HTTPS policy, local TLS compatibility, headers, body and JSON limits");
}

static void profileTests(){
    Json first=Json::parse(R"({"userslug":"qa","following":false,"followingCount":2,"users":[{"uid":1,"username":"A"}],"pagination":{"currentPage":1,"pageCount":2}})");
    auto second=first;
    second["users"][0]["uid"]=2u;
    second["users"][0]["username"]="B";
    second["pagination"]["currentPage"]=2u;
    Users list;
    unsigned pages=0;
    assert(readPage(first,"qa","following",1,pages,list) && pages==2 && list.size()==1);
    assert(readPage(second,"qa","following",2,pages,list) && list.size()==2);
    assert(!readPage(second,"qa","following",2,pages,list));
    auto empty=Json::parse(R"({"users":[],"followerCount":0,"pagination":{"currentPage":1,"pageCount":1}})");
    list.clear();pages=0;
    assert(readPage(empty,"qa","followers",1,pages,list) && list.empty());
    empty["followerCount"]=1u;
    assert(!readPage(empty,"qa","followers",1,pages,list));
    pages=0;
    assert(!readPage(first,"other","following",1,pages,list));
    assert(!readPage(second,"qa","following",1,pages,list));
    auto wrong=first;
    wrong["pagination"]["pageCount"]=maxPages+1;
    assert(!readPage(wrong,"qa","following",1,pages,list));
    wrong=first;wrong.erase("users");
    assert(!readPage(wrong,"qa","following",1,pages,list));
    assert(!readPage(Json{},"qa","followers",1,pages,list));
    HttpInfo info;
    assert(publicPage("../","followers",1,info).is_null());
    assert(publicPage("qa","other",1,info).is_null());
    assert(!refresh("..") && !refresh("profile/other") && !refresh("a?b") && !pending());
    std::puts("PASS NodeBB public users collection, pagination, errors and empty list");
}

static const char *version(DWORD protocol){
    if(protocol==tls13)return "1.3";
    if(protocol==tls12)return "1.2";
    return "unreported";
}
static int publicProfile(){
    bool available=true;
    // Xerxes has a publicly identified staff profile. Only inspect page
    // one to check the public schema. Never print identifiers or usernames.
    for(const char *group:{"following","followers"}){
        HttpInfo info;
        auto j=publicPage("xerxes",group,1,info);
        unsigned pages=0;
        Users users;
        bool ok=readPage(j,"xerxes",group,1,pages,users);
        std::printf("%s public %s TLS %s HTTP %lu schema=%s\n",
            ok?"PASS":"UNAVAILABLE",group,version(info.protocol),info.status,ok?"users":"unconfirmed");
        available&=ok;
    }
    return available?0:2;
}
int main(int argc,char **argv){
    policyTests();
    profileTests();
    Results parsed;
    Users playing;
    auto row=Json::parse(R"({"hostname":"^2Game ^7A","password":true,"players":[{"id":29}],"map":"mp_array","gametype":"dom","maxplayers":16})");
    row["game"]=game;
    auto other=row;
    other["game"]="t6mp";
    auto invalid=row;
    invalid["maxplayers"]=-3;
    parseDirectory(Json::array({row,invalid,other,nullptr}),parsed,playing);
    assert(parsed.valid && parsed.servers.size()==1 && parsed.servers[0].name=="Game A");
    assert(parsed.servers[0].players==1 && parsed.servers[0].locked);
    mutual({{12,"A"},{29,"B"},{47,"C"}},{{12,"A"},{29,"B"},{154,"D"}},playing,parsed);
    assert(parsed.friends.size()==2 && parsed.friends[0].name=="B" && parsed.friends[1].game.empty());
    std::printf("PASS %s modes, list, labels, mutual follows, unknown presence\n",game);
    if(argc==1)return 0;
    if(argc!=2)return 1;
    if(!std::strcmp(argv[1],"--public-profile"))return publicProfile();
    if(std::strcmp(argv[1],"--public"))return 1;
    assert(refresh());
    assert(!refresh());
    const DWORD start=GetTickCount();
    while(!poll(parsed)){
        if(GetTickCount()-start>30000)return 1;
        Sleep(10);
    }
    std::printf("%s public directory TLS %s HTTP %lu, %zu servers\n",game,
                version(directoryInfo.protocol),directoryInfo.status,parsed.servers.size());
    if(!parsed.valid || parsed.servers.empty() || directoryInfo.status!=200)return 1;
    std::printf("PASS %s public HTTPS directory returned %zu servers\n",game,parsed.servers.size());
}
