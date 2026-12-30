#pragma once
#include <windows.h>
#include <zlib/zlib.h>
#include <string>
#include <string_view>
#include <cstring>
// Retail PC data only. Identify a matching build cheaply without hashing
// gigabytes on the UI thread. This is a presence check, not repair or DRM.
namespace NexoContent {
struct Map { const char *name; unsigned pack; };
struct File { const char *path,*map; unsigned pack,bytes,signature; };
static constexpr Map maps[]={
    {"zombie_cod5_prototype",4},
    {"zombie_cod5_asylum",4},
    {"zombie_cod5_sumpf",4},
    {"zombie_cod5_factory",4},
    {"mp_berlinwall2",8},
    {"mp_discovery",8},
    {"mp_kowloon",8},
    {"mp_stadium",8},
    {"zombie_cosmodrome",8},
    {"mp_gridlock",16},
    {"mp_hotel",16},
    {"mp_outskirts",16},
    {"mp_zoo",16},
    {"zombie_coast",16},
    {"mp_area51",32},
    {"mp_drivein",32},
    {"mp_golfcourse",32},
    {"mp_silo",32},
    {"zombie_temple",32},
    {"zombie_moon",64},
};
static constexpr File files[]={
    {"main/iw_38.iwd",nullptr,4,167648499,0xddc88e7fu},
    {"main/iw_39.iwd",nullptr,4,3133855,0xcbe53d6eu},
    {"main/iw_40.iwd",nullptr,4,164454536,0x37bdaa2fu},
    {"main/iw_41.iwd",nullptr,4,47956606,0x24c2d4e0u},
    {"zone/common/zombie_cod5_prototype.ff","zombie_cod5_prototype",4,34409632,0x3c24e209u},
    {"zone/common/zombie_cod5_prototype_patch.ff","zombie_cod5_prototype",4,344672,0x9441971au},
    {"zone/common/zombie_cod5_asylum.ff","zombie_cod5_asylum",4,38953888,0xb0dac7f6u},
    {"zone/common/zombie_cod5_asylum_patch.ff","zombie_cod5_asylum",4,349504,0xaaf072a8u},
    {"zone/common/zombie_cod5_sumpf.ff","zombie_cod5_sumpf",4,53923680,0xb5c2ed98u},
    {"zone/common/zombie_cod5_sumpf_patch.ff","zombie_cod5_sumpf",4,354112,0x4f61af85u},
    {"zone/common/zombie_cod5_factory.ff","zombie_cod5_factory",4,49017408,0x4e03cdb7u},
    {"zone/common/zombie_cod5_factory_patch.ff","zombie_cod5_factory",4,344864,0x681e8729u},
    {"main/iw_26.iwd",nullptr,8,167689623,0xc9125321u},
    {"main/iw_27.iwd",nullptr,8,34236681,0x9bb5c666u},
    {"main/iw_28.iwd",nullptr,8,49246556,0x66da0525u},
    {"zone/common/mp_berlinwall2.ff","mp_berlinwall2",8,39629696,0xbdc8d4deu},
    {"zone/common/mp_discovery.ff","mp_discovery",8,40051296,0xb39e14c5u},
    {"zone/common/mp_kowloon.ff","mp_kowloon",8,37526016,0x370f417eu},
    {"zone/common/mp_stadium.ff","mp_stadium",8,36094208,0xe7b97b3fu},
    {"zone/common/zombie_cosmodrome.ff","zombie_cosmodrome",8,53103328,0x4cbd0ee0u},
    {"zone/common/zombie_cosmodrome_patch.ff","zombie_cosmodrome",8,392032,0x55da7b3du},
    {"main/iw_29.iwd",nullptr,16,167585117,0x6fc67bf8u},
    {"main/iw_30.iwd",nullptr,16,167512358,0x0c0d27a8u},
    {"main/iw_31.iwd",nullptr,16,37617162,0xc8af62b0u},
    {"main/iw_32.iwd",nullptr,16,86400454,0xc55707e3u},
    {"zone/common/mp_gridlock.ff","mp_gridlock",16,41763328,0x9ebcedb4u},
    {"zone/common/mp_hotel.ff","mp_hotel",16,39513824,0x61f6a486u},
    {"zone/common/mp_outskirts.ff","mp_outskirts",16,40057952,0x5ca15f6du},
    {"zone/common/mp_zoo.ff","mp_zoo",16,38580928,0x848263cbu},
    {"zone/common/zombie_coast.ff","zombie_coast",16,53530144,0x167052f6u},
    {"zone/common/zombie_coast_patch.ff","zombie_coast",16,321504,0x324409f2u},
    {"main/iw_33.iwd",nullptr,32,167573964,0x0e3ec195u},
    {"main/iw_34.iwd",nullptr,32,105148803,0x97b9e83au},
    {"main/iw_35.iwd",nullptr,32,74960944,0x766bcc64u},
    {"zone/common/mp_area51.ff","mp_area51",32,42778144,0x13b425c2u},
    {"zone/common/mp_drivein.ff","mp_drivein",32,41128768,0xb3327619u},
    {"zone/common/mp_golfcourse.ff","mp_golfcourse",32,42010016,0x3ed05bbfu},
    {"zone/common/mp_silo.ff","mp_silo",32,43213536,0x6a4840d5u},
    {"zone/common/zombie_temple.ff","zombie_temple",32,56924128,0x0ce0e5eeu},
    {"zone/common/zombie_temple_patch.ff","zombie_temple",32,315136,0x312c359au},
    {"main/iw_36.iwd",nullptr,64,76551675,0x5d515cf6u},
    {"main/iw_37.iwd",nullptr,64,101718840,0xaf5936cau},
    {"zone/common/zombie_moon.ff","zombie_moon",64,51560800,0xf51bf8b5u},
    {"zone/common/zombie_moon_patch.ff","zombie_moon",64,89248,0x6b3cd083u},
};
inline bool matches(const std::string &base,const File &f){
    const auto path=base+"/"+f.path;
    HANDLE h=CreateFileA(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    LARGE_INTEGER length{};
    bool ok=GetFileSizeEx(h,&length) && length.QuadPart==f.bytes && f.bytes>=4096;
    unsigned char buf[4096];
    uLong crc=0;
    for(unsigned pos:{0u,f.bytes/2,f.bytes-4096}){
        DWORD n=0;
        if(!ok || SetFilePointer(h,pos,nullptr,FILE_BEGIN)!=pos || !ReadFile(h,buf,4096,&n,nullptr) || n!=4096){ok=false;break;}
        crc=crc32(crc,buf,n);
    }
    CloseHandle(h);
    return ok && crc==f.signature;
}
// The IWDs for each pack supply textures to both modes (including the
// Zombies skybox). Only fastfiles are private to a particular map.
inline constexpr unsigned consumers(const File &file){
    unsigned mask=0;
    for(unsigned i=0;i<sizeof maps/sizeof *maps;++i){
        const Map &map=maps[i];
        if(file.pack!=map.pack)continue;
        if(file.map){
            if(std::string_view(file.map)!=map.name)continue;
        }
        mask|=1u<<i;
    }
    return mask;
}
struct Inventory {
    unsigned present=0;
    template<typename Verify,typename Localized> unsigned detect(Verify verify,Localized localized) const{
        unsigned result=0;
        for(unsigned i=0;i<sizeof maps/sizeof *maps;i++)
            if(localized(maps[i].name))result|=1u<<i;
        for(const auto &f:files){
            const auto mask=consumers(f);
            if((result&mask) && !verify(f))result&=~mask;
        }
        return result;
    }
    bool available(const char *name) const{
        if(!name || !*name)return false;
        for(unsigned i=0;i<sizeof maps/sizeof *maps;i++)
            if(!_stricmp(maps[i].name,name))return (present&(1u<<i))!=0;
        return true; // leave base maps and mods to the stock loader
    }
    bool pack(unsigned mask,bool mp) const{
        bool any=false;
        for(const auto &m:maps){
            if(m.pack!=mask || mp!=(m.name[0]=='m'))continue;
            if(!available(m.name))return false;
            any=true;
        }
        return any;
    }
};
}
