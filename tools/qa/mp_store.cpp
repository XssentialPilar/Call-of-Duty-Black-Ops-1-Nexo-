#include <live/offline_profile_store.h>
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iterator>
#ifdef NDEBUG
#error Requires assertions
#endif
using Store=openblops::OfflineProfileStore;
using Snapshot=openblops::OfflineProfileSnapshot;
using Result=Store::LoadResult;
using Bytes=std::vector<unsigned char>;
constexpr unsigned version=100,bits=324062;
constexpr char first[]="openblops-mp-profile-0.dat",second[]="openblops-mp-profile-1.dat";
const std::string a=std::string(first)+".nxp",b=std::string(second)+".nxp";
static void output(const std::string &name,const Bytes &data){
    std::ofstream file(name,std::ios::binary);
    assert(file.write(reinterpret_cast<const char*>(data.data()),data.size()));
}
static Bytes input(const std::string &name){
    std::ifstream file(name,std::ios::binary);
    assert(file);
    return {std::istreambuf_iterator<char>(file),std::istreambuf_iterator<char>()};
}
static Bytes legacy(const Snapshot &s){
    Bytes data(32+s.bytes.size()+4);
    std::memcpy(data.data(),"OBMPPRF1",8);
    const unsigned header[]={1,version,bits,STATS_BUFFER_SIZE,127,0};
    std::memcpy(data.data()+8,header,sizeof header);
    std::memcpy(data.data()+32,s.bytes.data(),s.bytes.size());
    uint32_t h=2166136261u;
    for(size_t i=0;i<data.size()-4;++i)h=(h^data[i])*16777619u;
    std::memcpy(data.data()+data.size()-4,&h,4);
    return data;
}
static unsigned validations;
static bool valid(Snapshot &s){++validations;return s.Stats(1)[10]==17;}
static Result open(Store &f,Snapshot &s){return f.Load(first,second,version,bits,s,valid);}
int main(int argc,char **argv){
    assert(argc==2);
    Store profile;Snapshot s;
    if(!std::strcmp(argv[1],"write")){
        assert(std::filesystem::create_directory("fixtures"));
        std::filesystem::current_path("fixtures");
        assert(open(profile,s)==Result::Fresh);
        s.Stats(1)[10]=17;
        s.Stats(0)[7]=2;
        s.Stats(2)[27]=19;
        std::memcpy(s.Name(9),"special",8);
        const auto old=legacy(s);
        output(first,old);
        assert(open(profile,s)==Result::Loaded && profile.Save(s));
        assert(input(first)==old && !std::filesystem::exists(second));
        assert(input(a)!=old && input(b)!=old);
        Store split;
        assert(split.Load("cac-p2-a.dat","cac-p2-b.dat",version,2834,s,nullptr)==Result::Fresh);
        assert(split.Save(s));
        puts("PASS legacy read-only migration, MP and split CAC protected pairs");
    }else{
        assert(!std::strcmp(argv[1],"read"));
        std::filesystem::current_path("fixtures");
        assert(open(profile,s)==Result::Loaded && s.Stats(0)[7]==2 &&
               s.Stats(1)[10]==17 && s.Stats(2)[27]==19 && !std::strcmp(s.Name(9),"special"));
        Bytes old=input(first),beforeA=input(a),beforeB=input(b);
        Store other;Snapshot copy;
        assert(open(other,copy)==Result::Loaded);
        validations=0;
        assert(profile.Save(s) && input(a)==beforeA && input(b)==beforeB);
        assert(validations==0);
        std::memset(s.Name(0),'a',64);
        assert(!profile.Save(s));
        std::memset(s.Name(0),0,64);
        s.Stats(1)[10]=5;
        assert(!profile.Save(s) && input(a)==beforeA && input(b)==beforeB);
        assert(validations==1); // Still reject the new invalid generation.
        s.Stats(1)[10]=17;s.Stats(0)[7]=7;
        const auto lock=a+".lock";
        auto handle=CreateFileA(lock.c_str(),GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        assert(handle!=INVALID_HANDLE_VALUE && !profile.Save(s) && CloseHandle(handle));
        validations=0;
        assert(profile.Save(s) && validations==1); // Only the new generation.
        copy.Stats(0)[7]=8;
        assert(!other.Save(copy));
        assert(open(other,copy)==Result::Loaded && copy.Stats(0)[7]==7);
        assert(other.Load(first,second,version+1,bits,copy,valid)==Result::Unreadable && !other.Save(copy));
        assert(input(a)==beforeA && input(b)!=beforeB);
        // Restore a valid but stale pair of identical lengths while open.
        // The writer must re-read both generations and refuse the conflict.
        const auto newer=input(b);
        assert(newer.size()==beforeB.size());
        output(b,beforeB);
        s.Stats(0)[7]=9;
        validations=0;
        assert(!profile.Save(s) && validations==2 && input(a)==beforeA && input(b)==beforeB);
        output(b,newer);
        validations=0;
        assert(profile.Save(s) && validations==1);
        // A missing backup forces a full check and repair, even if the
        // newest file matches the previous successful commit.
        assert(std::filesystem::remove(b));
        s.Stats(0)[7]=10;
        validations=0;
        assert(profile.Save(s) && validations==2 && std::filesystem::exists(b));
        assert(open(other,copy)==Result::Loaded && copy.Stats(0)[7]==10);
        puts("PASS exact protected pair reuse, stale pair rejection, missing mirror repair");
        output(a,beforeA);output(b,newer);
        auto data=input(b);
        data.resize(data.size()/2);
        output(b,data);
        assert(open(profile,s)==Result::Loaded && s.Stats(0)[7]==2 && profile.Save(s));
        assert(input(b)!=data && open(profile,s)==Result::Loaded);
        output(a,Bytes(256*1024,0));output(b,old);
        assert(open(profile,s)==Result::Unreadable && !profile.Save(s));
        assert(input(first)==old && input(b)==old);
        assert(other.Load("cac-p2-a.dat","cac-p2-b.dat",version,2834,copy,nullptr)==Result::Loaded);
        output("cac-p3-a.dat.nxp",input("cac-p2-a.dat.nxp"));
        assert(other.Load("cac-p3-a.dat","cac-p3-b.dat",version,2834,copy,nullptr)==Result::Unreadable);
        puts("PASS reopen, writer conflict, atomicity, schema, recovery, no plaintext downgrade, slot binding");
    }
}
