// Win32 or x64, MSVC C++20. No game process or network required.
#ifdef NDEBUG
#error Run with assertions enabled
#endif
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <bcrypt.h>
#pragma comment(lib,"bcrypt.lib")
#include <cassert>
#include <cstdio>
#include <string>
#include "../../engine/overlay/src/client/bo1_match_name.h"
#include "../../engine/overlay/src/server_mp/bo1_match_identity.h"

static void testUpdates(){
    using BO1Match::keepName;
    using BO1Match::lockLocalName;
    static_assert(!lockLocalName(false,false,false)); // disconnected
    static_assert(!lockLocalName(true,true,true)); // local frontend
    static_assert(lockLocalName(true,true,false)); // host
    static_assert(lockLocalName(true,false,true)); // remote game, stale local map
    static_assert(lockLocalName(true,false,false));

    char fields[1024];
    const char accepted[32]="NEXO-02";
    assert(keepName(fields,"\\rate\\4000\\NaMe\\Bob\\snaps\\20\\NAME\\Other",accepted));
    assert(!std::strcmp(fields,"\\name\\NEXO-02\\rate\\4000\\snaps\\20"));
    assert(keepName(fields,"name\\Guest\\cl_voice\\1","Guest(1)"));
    assert(!std::strcmp(fields,"\\name\\Guest(1)\\cl_voice\\1"));
    assert(keepName(fields,"\\clanAbbrev\\\\name\\","Alpha One"));
    assert(!std::strcmp(fields,"\\name\\Alpha One\\clanAbbrev\\"));
    assert(keepName(fields,"\\hostname\\Test\\rate\\90000","Delta-1"));
    assert(!std::strcmp(fields,"\\name\\Delta-1\\hostname\\Test\\rate\\90000"));
    assert(!keepName(fields,nullptr,accepted));
    assert(!keepName(fields,"\\name\\Bob",""));
    const char noTerminator[]={'N','o'};
    assert(!keepName(fields,"\\name\\Bob",noTerminator));
    for(const char *bad:{"","\\","\\name","\\rate\\1000\\bad","\\name\\Bob;test",
                        "\\name\\a\nb","\\rate\\33\"","\\\\no_key"})
        assert(!keepName(fields,bad,accepted));
    std::string full="\\rate\\";
    full.resize(sizeof(fields)-sizeof("\\name\\NEXO-02"),'0');
    assert(keepName(fields,full.c_str(),accepted));
    assert(std::strlen(fields)==sizeof(fields)-1);
    assert(!keepName(fields,(full+"0").c_str(),accepted));
    assert(!keepName(fields,std::string(1024,'x').c_str(),accepted));
}

static void testAdmissions(){
    using namespace BO1Match;
    static_assert(sizeof(Id)==16);
    Admissions table;
    const auto secure=[](Id& id) noexcept {
        return BCryptGenRandom(nullptr,id.data(),static_cast<ULONG>(id.size()),
                               BCRYPT_USE_SYSTEM_PREFERRED_RNG)>=0;
    };
    assert(!table.owns(0,{}));
    assert(!table.admit(32,secure) && !table.admit(~0u,secure));
    for(unsigned i=0;i<32;++i){
        assert(table.admit(i,secure));
        const auto current=table.current(i);
        assert(table.owns(i,current));
        for(unsigned j=0;j<i;++j)assert(!table.owns(j,current));
    }
    const auto old=table.current(3);
    table.forget(3);
    assert(!table.owns(3,old));
    assert(table.admit(3,secure));
    assert(!table.owns(3,old));
    const auto other=table.current(8);
    assert(!table.admit(3,[&](Id& id){id=other;return true;}));
    assert(table.current(3)==Id{} && table.owns(8,other));
    assert(!table.admit(8,[](Id&){return false;}));
    assert(!table.owns(8,other));
    assert(!table.admit(4,[](Id& id){id={};return true;}));
    const auto unchanged=table.current(10);
    unsigned calls=0;
    assert(table.admit(11,[&](Id& id){
        if(++calls==1){id=unchanged;return true;}
        return secure(id);
    }));
    assert(calls==2 && table.owns(10,unchanged) && !table.owns(11,unchanged));
    table.reset();
    for(unsigned i=0;i<32;++i)assert(table.current(i)==Id{});
}

int main(){
    testUpdates();
    testAdmissions();
    std::puts("PASS match names, settings updates, 32 private admissions, renewal and collision handling");
}
