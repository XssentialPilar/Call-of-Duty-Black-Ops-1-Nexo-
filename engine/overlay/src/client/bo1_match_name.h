#pragma once
#include <cstring>
#include <string_view>

namespace BO1Match {
// The local menu runs as a connected client on its own frontend map.
// For a remote game the local sv_mapname can still be that old frontend.
constexpr bool lockLocalName(bool connected,bool localServer,bool menuMap) noexcept {
    return connected && !(localServer && menuMap);
}

// Preserve the server's accepted spelling, including guest numbers and
// collision suffixes. Info_ValueForKey ignores case, but Info_RemoveKey does
// not, so remove every spelling in one bounded pass. A bad update never
// modifies the live userinfo. Other fields stay in their original order.
template<size_t N,size_t M>
bool keepName(char (&staged)[N],const char *input,const char (&accepted)[M]) noexcept {
    if(!input || !*input || !accepted[0])return false;
    const auto end=static_cast<const char*>(std::memchr(accepted,0,M));
    if(!end)return false;
    const std::string_view player(accepted,size_t(end-accepted));
    if(player.find_first_of("\\;\"\r\n")!=player.npos)return false;
    size_t length=0;
    while(length<N && input[length])++length;
    if(length>=N || player.size()+sizeof("\\name\\")>N)return false;
    std::string_view rest(input,length);
    if(rest.find_first_of(";\"\r\n")!=rest.npos)return false;
    if(rest.front()=='\\')rest.remove_prefix(1);
    if(rest.empty())return false;
    size_t out=0;
    const auto pair=[&](std::string_view key,std::string_view value){
        if(out+2+key.size()+value.size()>=N)return false;
        staged[out++]='\\';
        std::memcpy(staged+out,key.data(),key.size());out+=key.size();
        staged[out++]='\\';
        if(!value.empty())std::memcpy(staged+out,value.data(),value.size());
        out+=value.size();
        return true;
    };
    if(!pair("name",player))return false;
    for(;;){
        const auto sep=rest.find('\\');
        if(!sep || sep==rest.npos)return false;
        const auto key=rest.substr(0,sep);
        rest.remove_prefix(sep+1);
        const auto next=rest.find('\\');
        const bool isName=key.size()==4 && (key[0]|32)=='n' && (key[1]|32)=='a' &&
                          (key[2]|32)=='m' && (key[3]|32)=='e';
        if(!isName && !pair(key,rest.substr(0,next)))return false;
        if(next==rest.npos)break;
        rest.remove_prefix(next+1);
    }
    staged[out]=0;
    return true;
}
}
