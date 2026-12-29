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
    for(auto &missing:files){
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
