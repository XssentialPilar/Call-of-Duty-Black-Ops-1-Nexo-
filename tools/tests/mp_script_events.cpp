// Supply the six extracted PC script inputs in a temporary directory.
// No script or asset is distributed. Run the actual source adapter offline.
#define BO1_LOCAL_MODULES
#define KISAK_EXPERIMENTAL_SPLITSCREEN
#include <cassert>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
enum scriptInstance_t { SCRIPTINSTANCE_SERVER, SCRIPTINSTANCE_CLIENT };
static bool eligible=true, local=true;
bool BO1_Local(){return local;}
bool SV_IsCustomMatchBotSession(){return eligible;}
int I_stricmp(const char *a,const char *b){return _stricmp(a,b);}
void BO1_Trace(const char *){}
const char *va(const char *s,...){return s;}
static std::vector<char> scratch;
char *Hunk_AllocateTempMemoryHigh(int n,const char *){
    assert(n>0 && n<1024*1024);
    scratch.resize(n);
    return scratch.data();
}
#include <clientscript/bo1_match_events.inl>
int main(int argc,char **argv){
    assert(argc==2);
    for(auto file:{"gametypes/_rank","gametypes/_persistence","gametypes/_globallogic_score",
                   "_challenges","_medals","gametypes/_globallogic"}){
        std::string path=std::string("maps/mp/")+file+".gsc";
        const auto src=std::filesystem::path(argv[1])/(std::filesystem::path(path).filename().string()+".qa");
        std::ifstream input(src,std::ios::binary);
        assert(input);
        std::string s(std::istreambuf_iterator<char>(input),{});
        while(!s.empty() && !s.back())s.pop_back();
        assert(!s.empty());
        const int len=int(s.size());
        int n=len;
        auto adapt=[&](scriptInstance_t inst){
            return LocalEvents::prepare(inst,path.c_str(),s.data(),&n);
        };
        eligible=false;
        assert(adapt(SCRIPTINSTANCE_SERVER)==s.data() && n==len);
        eligible=true;local=false;
        assert(adapt(SCRIPTINSTANCE_SERVER)==s.data() && n==len);
        local=true;
        assert(adapt(SCRIPTINSTANCE_CLIENT)==s.data() && n==len);
        auto *out=adapt(SCRIPTINSTANCE_SERVER);
        assert(out!=s.data() && out[n]==0 && int(strlen(out))==n);
        const std::string result(out);
        assert(result.find("__serviceOnly")==std::string::npos);
        if(path.ends_with("/_globallogic.gsc")){
            const auto start=s.find("setTopPlayerStats( )");
            const auto end=s.find("placement = ",start);
            assert(start!=s.npos && end!=s.npos);
            assert(result.starts_with(s.substr(0,start)) && result.ends_with(s.substr(end)));
            assert(result.find("isDefined( level.placement[\"all\"] )")!=result.npos);
        }
        if(path.ends_with("/_persistence.gsc")){
            for(auto key:{"xpreward","cpreward","unlockitem","unlocklvl","maxval","exclude"}){
                auto count=[&](const std::string &a){
                    size_t i=0,found=0;
                    while((i=a.find(key,i))!=a.npos){++found;++i;}
                    return found;
                };
                assert(count(s)>0 && count(result)==count(s));
            }
        }
        std::string unknown="unrecognized version";
        n=int(unknown.size());
        assert(LocalEvents::prepare(SCRIPTINSTANCE_SERVER,path.c_str(),unknown.data(),&n)==unknown.data());
        printf("PASS %s\n",file);
    }
    assert(BO1_LocalEventsActive() && LocalEvents::scripts.load()==63);
    BO1_ResetLocalEvents();
    assert(!BO1_LocalEventsActive() && !LocalEvents::scripts.load());
}
