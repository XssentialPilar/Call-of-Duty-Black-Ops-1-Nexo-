// Isolated x86 QA client. Never deployed or loaded by the game.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <win32/bo1_locale_api.h>
#include <iostream>
#include <string>
int wmain(int argc, wchar_t **argv) {
    if (argc!=2 || !SetDllDirectoryW(L""))return 2;
    HMODULE dll=LoadLibraryExW(argv[1],nullptr,LOAD_WITH_ALTERED_SEARCH_PATH);
    if(!dll)return 3;
    auto connect=reinterpret_cast<NexoLocale::Connect>(GetProcAddress(dll,"NexoLanguages_v1"));
    if(!connect || connect(NexoLocale::version+1))return 4;
    const auto *service=connect(NexoLocale::version);
    if(!NexoLocale::accept(service))return 5;
    std::string cmd;
    unsigned mask=0;
    int refresh=0;
    while(std::cin>>cmd>>mask>>refresh) {
        if(cmd=="retail"){
            using Inspect=unsigned (__cdecl *)(const wchar_t*);
            auto retail=reinterpret_cast<Inspect>(GetProcAddress(dll,"NexoRetail_v1"));
            if(!retail)return 7;
            std::cout<<retail(L".");
        }
        else if(cmd=="preferred")std::cout<<service->preferred(mask);
        else if(cmd=="extensions"){service->refresh(refresh);std::cout<<service->extensions();}
        else if(cmd=="maps")std::cout<<service->maps(mask,refresh,0);
        else if(cmd=="mounted"){
            int slot;
            if(!(std::cin>>slot))return 6;
            std::cout<<service->maps(mask,refresh,slot);
        }
        else if(cmd=="languages")std::cout<<service->refresh(refresh);
        else if(cmd=="speech")std::cout<<service->voiceMask(refresh);
        else if(cmd=="revision") {
            std::string path;
            std::cin >> path;
            std::cout<<service->hasVoice(mask,path.c_str());
        }
        else if(cmd=="clip") {
            std::string path;
            std::cin >> path;
            unsigned char bytes[32]{};
            auto n=service->streamVoice(mask,path.c_str(),unsigned(refresh),bytes,sizeof bytes);
            const unsigned used= n>unsigned(refresh)?(n-unsigned(refresh)<32?n-unsigned(refresh):32):0;
            std::cout<<(service->hasVoice(mask,path.c_str())!=0)<<' '<<n;
            for(unsigned j=0;j<used;++j)std::cout<<' '<<unsigned(bytes[j]);
        }
        else if(cmd=="subtitles") {service->refresh(refresh);std::cout<<service->subtitleMask();}
        else if(cmd=="cue") {
            std::string id;
            std::cin >> id;
            const auto *p=service->subtitle(mask,id.c_str());
            std::cout<<(p?p:"-");
        }
        else if(cmd=="text") {
            std::string id;
            std::cin >> id;
            auto p=service->text(mask,id.c_str());
            std::cout<<(p?p:"-");
        } else return 6;
        std::cout<<std::endl;
    }
    service->shutdown();
    FreeLibrary(dll);
    return 0;
}
