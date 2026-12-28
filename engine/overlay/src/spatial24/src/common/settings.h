#pragma once
#include "shared_memory_ipc.hpp"
#undef small
#include "../layouts/layouts.h"
#include <windows.h>
#undef small
#include <cwchar>
#include <string>
#include <cstdlib>

namespace spatial24 {
enum class Algo { VBAP, AllRAD, DBAP, WFS };
struct Settings {
    bool bridge{},diagnostics{},monoSubs{},centerUI{},enabled{};
    Algo algo{};
    unsigned order=3,frames=256,subCount=0;
    float elevation=1.f,crossover=80.f,lfeGain=1.f,rolloff=6.f;
    std::wstring ini,device,sofa,record,osc,backend,layoutName,remap;
    std::wstring get(const wchar_t* key,const wchar_t* def=L"")const{
        wchar_t data[2048]{};
        GetPrivateProfileStringW(L"audio",key,def,data,2048,ini.c_str());
        return data;
    }
    bool read(const std::wstring& path){
        ini=path;
        enabled=GetFileAttributesW(path.c_str())!=INVALID_FILE_ATTRIBUTES;
        auto mode=get(L"mode",L"embedded_x86");
        bridge=mode==L"daemon_x64";
        if(!bridge && mode!=L"embedded_x86")return false;
        auto type=get(L"spatializer",L"vbap3d");
        if(type==L"allrad_hoa" || type==L"allrad_3oa")algo=Algo::AllRAD;
        else if(type==L"dbap")algo=Algo::DBAP;
        else if(type==L"wfs")algo=Algo::WFS;
        else if(type!=L"vbap3d")return false;
        layoutName=get(L"layout",L"auto");
        backend=get(L"backend",L"XAudio2_Native");
        device=get(L"device_name",get(backend==L"ASIO_64bit"?L"asio_device_name":L"wasapi_device_id").c_str());
        sofa=get(L"hrtf_sofa_path");record=get(L"record_path");osc=get(L"adm_osc_host_port");
        remap=get(L"channel_remap");
        diagnostics=get(L"diagnostics")==L"1";
        const auto ui=get(L"ui_2d_bus",L"FL_FR");
        centerUI=ui==L"FL_FC_FR";
        if(!centerUI && ui!=L"FL_FR")return false;
        auto subs=get(L"lfe_mode",L"native");
        monoSubs=subs==L"dual_mono" || subs==L"mono";
        if(subs==L"dual_mono" || subs==L"stereo")subCount=2;
        else if(subs==L"corners")subCount=4;
        else if(subs==L"front_rear")subCount=8;
        else if(subs!=L"mono" && subs!=L"native")return false;
        bool ok=true;
        auto value=[&](const wchar_t* key,const wchar_t* def,float lo,float hi,bool integer=false) {
            auto str=get(key,def);wchar_t* end=nullptr;
            const float x=std::wcstof(str.c_str(),&end);
            if(end==str.c_str()||*end || !(x>=lo&&x<=hi) || (integer&&x!=std::floor(x))){ok=false;return lo;}
            return x;
        };
        order=unsigned(value(L"hoa_order",L"3",1,7,true));
        frames=unsigned(value(L"buffer_frames",L"256",64,512,true));
        crossover=value(L"lfe_crossover_hz",L"80",60,120);
        lfeGain=std::pow(10.f,value(L"lfe_gain_db",L"0",0,10)/20.f);
        rolloff=value(L"rolloff_db",L"6",1,18);
        elevation=value(L"elevation_scale",L"1",0,2);
        return ok && !(frames&(frames-1));
    }
    bool loadPreset(Layout& d) const {
        if(layoutName.size()>=80)return false;
        char name[80]{};
        for(unsigned i=0;i<layoutName.size();++i){
            if(layoutName[i]>127)return false;
            name[i]=char(layoutName[i]);
        }
        return preset(name,d);
    }
    bool finalize(Layout& d,unsigned* pin)const{
        if(!d.count||d.count>MaxPins)return false;
        unsigned subs=0;
        for(unsigned i=0;i<d.count;++i)subs+=d.speakers[i].lfe;
        if(subs>=d.count||subs>8)return false;
        if(subCount && subs!=subCount){
            if(d.order||d.count-subs+subCount>MaxPins)return false;
            unsigned n=0;
            for(unsigned i=0;i<d.count;++i)if(!d.speakers[i].lfe)d.speakers[n++]=d.speakers[i];
            for(unsigned i=0;i<subCount;++i){
                auto &sp=d.speakers[n++];sp=Speaker{};sp.lfe=true;
                std::snprintf(sp.label,sizeof sp.label,"LFE%u",i+1);
                const float a2[]={-60,60},a4[]={-45,45,-135,135},a8[]={-65,-25,25,65,-115,-155,155,115};
                sp.az=subCount==2?a2[i]:subCount==4?a4[i]:a8[i];
            }
            d.count=n;
        }
        for(unsigned i=0;i<d.count;++i)pin[i]=i;
        if(remap.empty())return true;
        bool seen[MaxPins]{};
        const wchar_t* p=remap.c_str();
        for(unsigned j=0;j<d.count;++j){
            wchar_t *end{};
            const auto n=wcstoul(p,&end,10);
            if(p==end || n<1 || n>d.count || seen[n-1] || *end!=(j+1==d.count?L'\0':L','))return false;
            seen[n-1]=true;pin[j]=unsigned(n-1);p=end+1;
        }
        return true;
    }
};
}
