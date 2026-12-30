#pragma once
#include <windows.h>
#include <string>
#include <string_view>

namespace WindowsPreference {
// These numbers are T5/LocalLanguage slots, not StringEd manifest columns.
// A track's verified mask is the only source of available choices.
using Tag=std::wstring_view;
struct Locale { Tag language,script,region; };
inline Locale parse(Tag raw,wchar_t (&buf)[LOCALE_NAME_MAX_LENGTH]){
    if(raw.empty() || raw.size()>=LOCALE_NAME_MAX_LENGTH)return {};
    for(size_t i=0;i<raw.size();++i){
        wchar_t c=raw[i];
        if(c>=L'A' && c<=L'Z')c+=L'a'-L'A';
        buf[i]=c==L'_'?L'-':c;
    }
    Tag tag(buf,raw.size());
    auto take=[&](){
        const auto end=tag.find(L'-');
        const auto part=tag.substr(0,end);
        tag=end==Tag::npos?Tag{}:tag.substr(end+1);
        return part;
    };
    Locale out{take(),{},{}};
    auto next=take();
    if(next.size()==4){out.script=next;next=take();}
    if(next.size()==2 || next.size()==3)out.region=next;
    return out;
}
inline int select(Tag tag,Tag regional,unsigned mask){
    wchar_t a[LOCALE_NAME_MAX_LENGTH],b[LOCALE_NAME_MAX_LENGTH];
    auto [lang,script,region]=parse(tag,a);
    // A number/date format may refine a neutral language. It must never
    // replace an explicit UI region or select a different language.
    if(region.empty() && script.empty()){
        const auto hint=parse(regional,b);
        if(hint.language==lang){region=hint.region;script=hint.script;}
    }
    auto offer=[mask](unsigned slot){return mask&(1u<<slot)?int(slot):-1;};
    if(lang==L"es"){
        if(region==L"es")return offer(6);
        for(auto code:{L"419",L"mx",L"us",L"ar",L"bo",L"cl",L"co",L"cr",L"cu",L"do",
                       L"ec",L"gt",L"hn",L"ni",L"pa",L"pe",L"pr",L"py",L"sv",L"uy",L"ve"})
            if(region==code)return offer(19);
        return -1;
    }
    if(lang==L"zh"){
        if(script==L"hans" || (script.empty() && (region==L"cn" || region==L"sg")))return offer(18);
        return -1;
    }
    if(lang==L"pt")return region==L"br"?offer(14):-1;
    if(lang==L"en")return region==L"gb" && offer(7)>=0?7:offer(0);
    if(lang==L"fr")return region==L"ca" && offer(2)>=0?2:offer(1);
    if(lang==L"de")return region==L"at" && offer(4)>=0?4:offer(3);
    if(lang==L"it")return offer(5);
    if(lang==L"ru")return offer(8);
    if(lang==L"pl")return offer(9);
    if(lang==L"ko")return offer(10);
    if(lang==L"ja")return offer(11)>=0?11:offer(13);
    if(lang==L"cs")return offer(12);
    if(lang==L"tr")return offer(15);
    if(lang==L"nl")return offer(16);
    if(lang==L"uk")return offer(17);
    return -1;
}
inline int first(Tag names,Tag regional,unsigned mask){
    // MUI_LANGUAGE_NAME returns an ordered MULTI_SZ including its final NUL.
    while(!names.empty()){
        const auto end=names.find(L'\0');
        if(end==Tag::npos || end==0)break;
        const auto tag=names.substr(0,end);
        const int slot=select(tag,regional,mask);
        if(slot>=0)return slot;
        // MUI can append a fallback language pack of a different region
        // (e.g. es-MX, es-ES, en-US for a single es-419 user preference).
        // Don't reinterpret such fallback packs as the requested region.
        wchar_t buf[LOCALE_NAME_MAX_LENGTH];
        const auto lang=parse(tag,buf).language;
        if(lang==L"es")mask&=~((1u<<6)|(1u<<19));
        if(lang==L"pt")mask&=~(1u<<14);
        if(lang==L"zh")mask&=~(1u<<18);
        names.remove_prefix(end+1);
    }
    return -1;
}
inline int __cdecl preferred(unsigned mask)try{
    if(!(mask&0xfffffu))return -1;
    const auto kernel=GetModuleHandleW(L"kernel32.dll");
    if(!kernel)return -1;
    const auto localeName=reinterpret_cast<decltype(&GetUserDefaultLocaleName)>(
        GetProcAddress(kernel,"GetUserDefaultLocaleName"));
    const auto names=reinterpret_cast<decltype(&GetUserPreferredUILanguages)>(
        GetProcAddress(kernel,"GetUserPreferredUILanguages"));
    wchar_t regional[LOCALE_NAME_MAX_LENGTH]{};
    if(!localeName || !localeName(regional,LOCALE_NAME_MAX_LENGTH))regional[0]=0;
    if(names){
        ULONG count=0,size=0;
        if(names(MUI_LANGUAGE_NAME,&count,nullptr,&size) && size>1 && size<=65536){
            std::wstring list(size,L'\0');
            if(names(MUI_LANGUAGE_NAME,&count,list.data(),&size) && count && size<=list.size())
                return first(Tag(list.data(),size),regional,mask);
        }
    }
    // Older systems without MUI names still expose a display LANGID. Never
    // infer it from the keyboard layout, geographic location or ANSI page.
    const auto locale=MAKELCID(GetUserDefaultUILanguage(),SORT_DEFAULT);
    wchar_t language[16]{},region[16]{};
    if(!GetLocaleInfoW(locale,LOCALE_SISO639LANGNAME,language,16))return -1;
    std::wstring tag=language;
    if(GetLocaleInfoW(locale,LOCALE_SISO3166CTRYNAME,region,16)>1){
        tag+=L'-';tag+=region;
    }
    return select(tag,regional,mask);
}catch(...){return -1;}
}
