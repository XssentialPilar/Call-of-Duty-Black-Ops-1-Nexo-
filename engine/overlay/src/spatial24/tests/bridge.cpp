#include "../src/hook_x86/transport.h"
#include <memory>
#include <limits>
#include <filesystem>
#include <fstream>
#include <cmath>
using namespace spatial24;
#define CHECK(v) do{ if(!(v)){std::fprintf(stderr,"error at line %d\n",__LINE__);return 1;}}while(0)
int wmain(int argc,wchar_t** argv){
    if(argc!=2)return 1;
    const std::filesystem::path root=std::filesystem::absolute(argv[1]);
    const auto path=root/("sweep_"+std::to_string(GetCurrentProcessId())+".wav");
    const auto ini=root/("test_"+std::to_string(GetCurrentProcessId())+".ini");
    CHECK(!std::filesystem::exists(path)&&!std::filesystem::exists(ini));
    {
        std::ofstream file(ini);
        file<<"[audio]\nmode=daemon_x64\nlayout=Dolby_Atmos_Cinema_64ch\nbackend=RF64_Multichannel_Recorder\nwrite_stats=1\nrecord_path="<<path.string()<<"\n";
    }
    // Use the same x86 dynamic ABI the two engines load. No physical audio.
    auto lib=LoadLibraryW(L"bo1_audio_hook_x86.dll");CHECK(lib);
    auto start=(Bridge*(__cdecl *)(const wchar_t*,const wchar_t*,unsigned,unsigned))GetProcAddress(lib,"openStream");
    auto send=(int(__cdecl *)(Bridge*,const Captured*,unsigned,unsigned,float))GetProcAddress(lib,"sendStream");
    auto stop=(void(__cdecl *)(Bridge*))GetProcAddress(lib,"closeStream");
    CHECK(start&&send&&stop);
    CHECK(!start(root.c_str(),ini.c_str(),0,sizeof(Captured)));
    Bridge* p=start(root.c_str(),ini.c_str(),Ring::version,sizeof(Captured));CHECK(p);
    DWORD flags{};
    CHECK(GetHandleInformation(p->mapping,&flags) && !(flags&HANDLE_FLAG_INHERIT));
    HANDLE child{};
    CHECK(DuplicateHandle(GetCurrentProcess(),p->child,GetCurrentProcess(),&child,0,FALSE,DUPLICATE_SAME_ACCESS));
    for(int i=0;i<500 && !p->ring->online.load();++i)Sleep(10);
    CHECK(p->ring->online==1 && p->ring->outputPins==64);
    auto v=std::make_unique<Captured[]>(128);
    for(int j=0;j<128;++j){
        v[j].ready=true;
        auto& m=v[j].m;m.id=j+1;m.channels=1;m.bus=WORLD_3D;m.gain[0]=.005f;
        m.aed={float(j*13%360)-180,float(j%90),5};
        for(unsigned f=0;f<480;++f)v[j].planes[0][f]=std::sin(float(f*(1+j%10))*.0130899694f);
    }
    CHECK(!send(p,v.get(),128,480,-1.f));
    CHECK(!send(p,v.get(),128,480,2.51f));
    CHECK(!send(p,v.get(),128,480,std::numeric_limits<float>::quiet_NaN()));
    CHECK(p->ring->head==0);
    for(unsigned i=0;i<100;++i){
        CHECK(!send(p,v.get(),128,480,i?1.f:2.5f));
        for(int k=0;k<500&&p->ring->tail!=p->ring->head;++k)Sleep(1);
        CHECK(p->ring->tail==p->ring->head);
    }
    CHECK(p->ring->heartbeat==200 && !p->ring->overruns && !p->ring->underruns);
    p->ring->close=1;
    CHECK(WaitForSingleObject(child,5000)==WAIT_OBJECT_0);
    CHECK(!send(p,v.get(),128,480,1.f));
    stop(p);CloseHandle(child);FreeLibrary(lib);
    std::ifstream f(path,std::ios::binary);char sig[4]{};
    f.read(sig,4);CHECK(!memcmp(sig,"RF64",4));
    f.seekg(116);float peak=0;
    for(unsigned i=0;i<48000;++i){
        float frame[64];CHECK(f.read((char*)frame,sizeof frame));
        for(auto x:frame){CHECK(std::isfinite(x));peak=(std::max)(std::abs(x),peak);}
    }
    CHECK(peak>.001f&&peak<.892f);
    std::printf("x86 DLL -> x64 128 voices, 200 blocks, 48000 frames RF64, peak %.4f. Return to native OK.\n",peak);
    return 0;
}