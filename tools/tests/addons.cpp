#include "../../engine/overlay/src/win32/bo1_addons.h"
#include <cassert>
#include <cstdio>
int main(int argc,char **argv){
    using namespace NexoContent;
    Inventory db;
    assert(!db.available("mp_hotel") && db.available("mp_nuked"));
    auto localized=[](const char*){return true;};
    auto present=[](const File &){return true;};
    db.present=db.detect(present,localized);
    assert(db.pack(4,false) && db.pack(8,true) && db.pack(64,false) && !db.pack(64,true));
    // MP arenas and Zombies levels share IWDs, not their map fastfiles.
    db.present=db.detect([](const File &f){return !f.map || f.map[0]!='m';},localized);
    for(unsigned pack:{8u,16u,32u})assert(db.pack(pack,false) && !db.pack(pack,true));
    assert(db.pack(4,false) && db.pack(64,false));
    db.present=db.detect([](const File &f){return f.map!=nullptr;},localized);
    assert(!db.present);
    int probes=0;
    db.present=db.detect([&](const File &f){
        ++probes;
        return f.pack==8 && (!f.map || !strcmp(f.map,"zombie_cosmodrome"));
    },[](const char *name){return !strcmp(name,"zombie_cosmodrome");});
    assert(probes==5 && db.available("zombie_cosmodrome") && !db.available("mp_stadium"));
    for(auto &missing:files){
        assert(consumers(missing)!=0);
        db.present=db.detect([&](const File &f){return &f!=&missing;},localized);
        for(auto &m:maps){
            const bool excluded=missing.map?!strcmp(missing.map,m.name):missing.pack==m.pack;
            assert(db.available(m.name)!=excluded);
        }
    }
    for(auto &missing:maps){
        db.present=db.detect(present,[&](const char *name){return strcmp(name,missing.name)!=0;});
        assert(!db.available(missing.name));
        assert(!db.pack(missing.pack,missing.name[0]=='m'));
    }
    db.present=db.detect(present,localized);
    assert(db.available("MP_HOTEL") && !db.available(""));
    if(argc>1)for(auto &f:files)assert(matches(argv[1],f));
    printf("PASS %zu map dependencies, %zu files, removal and restoration\n",
           sizeof maps/sizeof *maps,sizeof files/sizeof *files);
}
