// Exercise the actual profile policy using an isolated in-memory INI.
#ifdef NDEBUG
#error Enable assertions for profile tests
#endif
#include <cassert>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#define MAX_PATH 260
static std::map<std::string,std::string> fakeValues;
static bool locked;
using HANDLE=int;
enum {INVALID_HANDLE_VALUE=-1, GENERIC_READ=1,FILE_SHARE_READ=1,OPEN_EXISTING=3,
      FILE_ATTRIBUTE_NORMAL=128,ERROR_FILE_NOT_FOUND=2};
static unsigned fileError;
static int openCount;
static HANDLE CreateFileA(const char*,int,int,void*,int,int,void*){
    if(fileError)return INVALID_HANDLE_VALUE;
    ++openCount;
    return 1;
}
static unsigned GetLastError(){return fileError;}
static void CloseHandle(HANDLE h){assert(h==1 && openCount==1);--openCount;}
static const char *BO1_Home(){return "sandbox";}
static const char *Dvar_GetString(const char *){return "PlayerHost";}
static unsigned GetPrivateProfileIntA(const char *,const char *k,int d,const char *){
    return fakeValues.count(k)?unsigned(std::stoi(fakeValues.at(k))):unsigned(d);
}
static bool WritePrivateProfileStringA(const char *,const char *k,const char *v,const char *){
    if(locked)return false;
    fakeValues[k]=v;return true;
}
static void GetPrivateProfileStringA(const char *,const char *k,const char *d,char *ptr,size_t n,const char *){
    strcpy_s(ptr,n,fakeValues.count(k)?fakeValues.at(k).c_str():d);
}
namespace records {
static int chosen[4];
static char names[8][17];
#include "../../engine/overlay/src/ui/bo1_player_prefs.inl"
}
int main(){
    using namespace records;
    using namespace localProfiles;
    assert(!privateOnline());
    assert(storeValue("BridgeOnly","1") && privateOnline());
    fileError=5;
    assert(privateOnline() && !openCount);
    fileError=ERROR_FILE_NOT_FOUND;
    assert(!privateOnline() && !openCount);
    fileError=0;
    assert(storeValue("BridgeOnly","0x") && privateOnline());
    assert(storeValue("BridgeOnly","0") && !privateOnline() && !openCount);
    setup();assert(chosen[0]==0 && !prompt && !strcmp(names[0],"PlayerHost"));
    for(int i=1;i<=8;++i){
        assert(setDefault(i));setup();assert(!prompt && chosen[0]==i-1);
        for(int a=0;a<4;a++)for(int b=a+1;b<4;b++)assert(chosen[a]!=chosen[b]);
    }
    assert(savesNames() && storeValue("SaveNames","0") && !savesNames());
    assert(setDefault(0));setup();assert(prompt && chosen[0]==0);
    assert(!setDefault(9) && !setDefault(-1));
    assert(renameSlot(names,2,"Sierra_3",true)==Result::Ok);
    setup();assert(!strcmp(names[2],"Sierra_3"));
    auto saved=fakeValues;
    assert(renameSlot(names,3,"sierra_3",true)==Result::Duplicate);
    assert(renameSlot(names,3,"-_-",true)==Result::Unavailable);
    assert(renameSlot(names,2,"3",true)==Result::Unavailable);
    assert(renameSlot(names,3,"w space",true)==Result::Unavailable);
    assert(renameSlot(names,2,"Alpha-1",false)==Result::Ok);
    setup();assert(!strcmp(names[2],"Alpha-1") && fakeValues==saved);
    assert(renameSlot(names,3,"Sierra_3",true)==Result::Duplicate);
    memset(temporary,0,sizeof temporary);
    setup();assert(!strcmp(names[2],"Sierra_3"));
    locked=true;
    assert(renameSlot(names,2,"Bravo",true)==Result::Unavailable && !setDefault(7));
    assert(fakeValues==saved && !strcmp(names[2],"Sierra_3") && preferred==0);
    puts("PASS local profile persistence, session, duplicate, I/O failure and lobby preferences");
}
