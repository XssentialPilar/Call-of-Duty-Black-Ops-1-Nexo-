// Keep the original eight numeric identities. Names never key the score files.
namespace localProfiles {
using Names=TemporaryNames;
// Only a name explicitly chosen in Player is shared. A Steam persona or
// automatically generated default is never promoted to a public alias.
// Engine readers can retain pointers after a mode transition. Publish
// immutable spellings rather than lending out a mutable menu buffer.
static std::atomic<const char *> primary{nullptr};
static Names temporary{};
static int preferred=1;
static bool prompt=false;
static bool path(char (&ini)[MAX_PATH]){
    const char *home=BO1_Home();
    if(!home || !*home)return false;
    const int n=snprintf(ini,sizeof ini,"%s\\mandos.ini",home);
    return n>0 && n<int(sizeof ini);
}
static int automatic(){
    char ini[MAX_PATH];
    if(!path(ini))return 1;
    const auto choice=GetPrivateProfileIntA("Profiles","LocalHost",1,ini);
    return choice<=8 ? int(choice) : 1;
}
static bool storeValue(const char *key,const char *value){
    char ini[MAX_PATH],check[64]{};
    if(!path(ini) || !WritePrivateProfileStringA("Profiles",key,value,ini))return false;
    GetPrivateProfileStringA("Profiles",key,"",check,sizeof check,ini);
    return strcmp(check,value)==0;
}
static bool privateOnline(){
    char ini[MAX_PATH];
    // A new player gets automatic routing. Do not treat an inaccessible
    // profile or a damaged preference as permission to expose a direct IP.
    if(!path(ini))return true;
    HANDLE file=CreateFileA(ini,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE)return GetLastError()!=ERROR_FILE_NOT_FOUND;
    char value[16]{};
    GetPrivateProfileStringA("Profiles","BridgeOnly","0",value,sizeof value,ini);
    CloseHandle(file);
    return strcmp(value,"0")!=0;
}
static bool savesNames(){
    char ini[MAX_PATH];
    return !path(ini) || GetPrivateProfileIntA("Profiles","SaveNames",1,ini)!=0;
}
static bool setDefault(int n){
    if(n<0 || n>8)return false;
    char value[]={char('0'+n),0};
    if(!storeValue("LocalHost",value))return false;
    preferred=n;
    return true;
}
static bool taken(const Names &list,int id,const char *s){
    for(int k=0;k<8;k++)if(k!=id && !_stricmp(list[k],s))return true;
    return false;
}
static bool valid(const char *s){
    return s && strlen(s)>=3 && strlen(s)<=16 &&
        strspn(s,"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-")==strlen(s) &&
        strspn(s,"_-")!=strlen(s);
}
static bool readNames(Names &slots) {
    char ini[MAX_PATH];
    if(!path(ini))return false;
    bool selected=false;
    for(int i=0;i<8;++i) {
        char key[]={'P',char('1'+i),0};
        char buf[64]{};
        GetPrivateProfileStringA("Profiles",key,"",buf,sizeof buf,ini);
        if(!i)selected=valid(buf);
        if(!i && !selected) snprintf(buf,sizeof buf,"%.16s",Dvar_GetString("name"));
        size_t n=0;
        for(const unsigned char c:buf) {
            if(!c || n==16) break;
            if((c>='a' && c<='z') || (c>='A' && c<='Z') || (c>='0' && c<='9') || c=='_' || c=='-') slots[i][n++]=char(c);
        }
        slots[i][n]=0;
        bool duplicate=false;
        for(int j=0;j<i;++j) if(!_stricmp(slots[j],slots[i])) duplicate=true;
        if(n<3 || duplicate) {
            for(int a=i+1;;++a) {
                snprintf(slots[i],sizeof slots[i],"Player%d",a);
                bool ok=true;
                for(int j=0;j<i;++j) if(!_stricmp(slots[j],slots[i])) ok=false;
                if(ok) break;
            }
        }
    }
    return selected;
}
static bool load(Names &slots){
    Names disk{};
    const bool selected=readNames(disk);
    memcpy(slots,disk,sizeof disk);
    for(int i=0;i<8;i++)if(temporary[i][0]){
        if(!taken(slots,i,temporary[i]))strcpy_s(slots[i],temporary[i]);
        else temporary[i][0]=0;
    }
    return selected || temporary[0][0];
}
// Only the main thread updates the aliases at explicit lifecycle boundaries.
// Do not set the archived name dvar or a temporary name would leak into cfg.
static void publish(const Names &slots,bool selected){
    static std::set<std::string> stable;
    if(&slots!=&names)memcpy(names,slots,sizeof names);
    const char *value=selected ? stable.emplace(names[0]).first->c_str() : nullptr;
    primary.store(value,std::memory_order_release);
}
static void restore(const Names *source){
    memset(temporary,0,sizeof temporary);
    if(source)for(int i=0;i<8;++i){
        const auto &s=(*source)[i];
        if(memchr(s,0,sizeof s) && valid(s))strcpy_s(temporary[i],s);
    }
    const bool selected=load(names);
    publish(names,selected);
}
enum class Result { Ok, Duplicate, Unavailable };
static Result renameSlot(Names &slots,int id,const char *value,bool permanent){
    if(unsigned(id)>=8 || !valid(value))return Result::Unavailable;
    Names disk{},live{};
    readNames(disk);
    load(live);
    if(taken(live,id,value) || taken(disk,id,value))return Result::Duplicate;
    if(permanent){
        char key[]={'P',char('1'+id),0};
        if(!storeValue(key,value))return Result::Unavailable;
        temporary[id][0]=0;
    }else strcpy_s(temporary[id],value);
    Names candidate{};
    const bool selected=load(candidate);
    if(strcmp(candidate[id],value))return Result::Unavailable;
    publish(candidate,selected);
    if(&slots!=&names)memcpy(slots,candidate,sizeof candidate);
    return Result::Ok;
}
} // localProfiles

static void setup() {
    const bool selected=localProfiles::load(names);
    localProfiles::publish(names,selected);
    localProfiles::preferred=localProfiles::automatic();
    localProfiles::prompt=localProfiles::preferred==0;
    for(int i=0;i<4;i++)chosen[i]=i;
    if(localProfiles::preferred>0){
        const int id=localProfiles::preferred-1;
        if(id<4)chosen[id]=0;
        chosen[0]=id;
    }
}
