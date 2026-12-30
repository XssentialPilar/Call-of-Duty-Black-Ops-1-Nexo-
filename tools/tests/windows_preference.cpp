// Compile as C++20 on Win32. The fixture never changes the user's settings.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "../../engine/languages/windows_preference.h"
#include <cassert>
#include <cstdio>

int main(){
    using WindowsPreference::Tag;
    using WindowsPreference::select;
    using WindowsPreference::first;
    using WindowsPreference::preferred;
    using namespace std::literals;
    constexpr unsigned all=(1u<<20)-1,spain=1u<<6,latin=1u<<19;
    const Tag tags[]={L"en-US",L"fr",L"fr-CA",L"de-DE",L"de-AT",L"it",L"es-ES",L"en-GB",
                      L"ru",L"pl-PL",L"ko",L"ja-JP",L"cs-CZ",L"ja",L"pt-BR",L"tr-TR",
                      L"nl-BE",L"uk-UA",L"zh-Hans",L"es-419"};
    for(int i=0;i<20;++i){
        assert(select(tags[i],L"",1u<<i)==i);
        assert(select(tags[i],L"",0)==-1);
    }
    for(auto tag:{L"es-MX",L"es-419",L"ES-ar",L"es_US",L"es-Latn-CO",L"es-VE-u-nu-latn"}){
        assert(select(tag,L"es-ES",all)==19);
        assert(select(tag,L"es-ES",spain)==-1);
    }
    assert(select(L"es-ES_tradnl",L"es-419",all)==6);
    assert(select(L"es-ES",L"es-MX",latin)==-1);
    assert(select(L"es",L"es-MX",all)==19);
    assert(select(L"es",L"es-ES",all)==6);
    assert(select(L"en",L"es-MX",latin)==-1);
    assert(select(L"es",L"en-US",all)==-1);
    assert(select(L"es-GQ",L"es-419",all)==-1);
    assert(select(L"pt-PT",L"pt-BR",all)==-1);
    assert(select(L"zh-Hant-CN",L"zh-CN",all)==-1);
    assert(select(L"zh-TW",L"",all)==-1);
    assert(select(L"zh-CN",L"",all)==18);
    assert(select(L"en-GB",L"",1)==0);
    assert(select(L"fr-CA",L"",2)==1);
    assert(first(L"es-ES\0fr-FR\0en-US\0\0"sv,L"es-MX",latin|3)==1);
    assert(first(L"hu-HU\0es-419\0en-US\0\0"sv,L"",all)==19);
    assert(first(L"es-MX\0\0"sv,L"es-ES",spain)==-1);
    assert(first(L"es-ES\0\0"sv,L"es-MX",latin)==-1);
    assert(first(L"es-MX\0es-ES\0en-US\0\0"sv,L"es-419",spain)==-1);
    assert(first(L"es-MX\0es-ES\0en-US\0\0"sv,L"es-419",spain|1)==0);
    assert(first(L"es-ES\0es-MX\0en-US\0\0"sv,L"es-ES",latin)==-1);
    assert(first(L"pt-PT\0pt-BR\0\0"sv,L"pt-PT",all)==-1);
    assert(first(L"zh-TW\0zh-CN\0\0"sv,L"zh-TW",all)==-1);
    assert(first(L"es-ES"sv,L"",all)==-1);
    assert(preferred(0)==-1);
    const int live=preferred(all);
    assert(live>=-1 && live<20);
    if(live>=0)assert(preferred(1u<<live)==live);
    printf("PASS Windows UI preferences. Live slot %d, Spain only %d, Latin America only %d\n",
           live,preferred(spain),preferred(latin));
}
