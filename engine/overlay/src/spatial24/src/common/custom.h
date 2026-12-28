#pragma once
#include "settings.h"
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <unordered_set>
#include <json.hpp>

namespace spatial24 {
namespace custom_detail {
using Json=nlohmann::json;
namespace fs=std::filesystem;

inline bool text(const Json &value,char (&dest)[24]) {
    if(!value.is_string())return false;
    const auto &s=value.get_ref<const std::string&>();
    if(s.empty() || s.size()>=sizeof(dest) || s.front()==' ' || s.back()==' ')return false;
    for(unsigned char c:s)if(c<32 || c==127)return false;
    std::memcpy(dest,s.c_str(),s.size()+1);
    return true;
}
inline bool number(const Json &j,const char *key,float &value,double low,double high,
                   const char *alternate=nullptr) {
    if(alternate && j.contains(alternate)){
        if(j.contains(key))return false;
        key=alternate;
    }
    auto it=j.find(key);
    if(it==j.end())return alternate==nullptr;
    if(!it->is_number())return false;
    const double v=it->get<double>();
    if(!(v>=low && v<=high))return false;
    value=float(v);return true;
}
inline bool boolean(const Json &j,const char *key,bool &value) {
    auto it=j.find(key);
    if(it==j.end())return true;
    if(!it->is_boolean())return false;
    value=it->get<bool>();return true;
}
inline bool speaker(const Json& j,Speaker& s) {
    if(!j.is_object())return false;
    for(auto it=j.begin();it!=j.end();++it){
        const auto& k=it.key();
        if(k!="label" && k!="az" && k!="azimuth_deg" && k!="el" && k!="elevation_deg"
            && k!="radius_m" && k!="delay_ms" && k!="trim_db" && k!="lfe"
            && k!="small" && k!="invert" && k!="role")return false;
    }
    if(!text(j.at("label"),s.label) || !number(j,"az",s.az,-180,180,"azimuth_deg")
        || !number(j,"el",s.el,-90,90,"elevation_deg") || !number(j,"radius_m",s.radius_m,.1,27)
        || !number(j,"delay_ms",s.delay_ms,0,200) || !number(j,"trim_db",s.trim_db,-60,12)
        || !boolean(j,"lfe",s.lfe) || !boolean(j,"invert",s.invert)
        || !boolean(j,"small",s.small))return false;
    if(j.contains("role")){
        if(!text(j.at("role"),s.role))return false;
        if(!_stricmp(s.role,"lfe")){
            if(j.contains("lfe") && !s.lfe)return false;
            s.lfe=true;
        }
    }
    s.az=-s.az; // JSON azimuth is positive left, the panner uses positive right.
    return !(s.lfe && s.small);
}
inline bool decode(const std::string& bytes,Settings &cfg,Layout& d) {
    // Reject ambiguous duplicate properties before the DOM can overwrite
    // earlier values. Limit nesting independently of the file size.
    std::unordered_set<std::string> keys[6];
    const auto root=Json::parse(bytes,[&](int depth,Json::parse_event_t event,Json& node){
        if(depth<0 || depth>4)throw std::invalid_argument("layout depth");
        if(event==Json::parse_event_t::object_start)keys[depth+1].clear();
        if(event==Json::parse_event_t::key && !keys[depth].insert(node.get<std::string>()).second)
            throw std::invalid_argument("duplicate key");
        return true;
    });
    if(!root.is_object())return false;
    for(auto it=root.begin();it!=root.end();++it){
        const auto& k=it.key();
        if(k!="speakers" && k!="channel_remap" && k!="name")return false;
    }
    if(root.contains("name") && !root.at("name").is_string())return false;
    const auto& array=root.at("speakers");
    if(!array.is_array() || array.empty() || array.size()>Capacity)return false;
    for(const auto &entry:array){
        auto& s=d.speakers[d.count];
        if(!speaker(entry,s))return false;
        for(unsigned i=0;i<d.count;++i){
            const Speaker& t=d.speakers[i];
            if(!_stricmp(s.label,t.label))return false;
            if(s.lfe || t.lfe)continue;
            if(s.el==t.el && (s.az==t.az || std::fabs(s.az-t.az)==360.f || std::fabs(s.el)==90.f))
                return false;
        }
        ++d.count;
    }
    if(root.contains("channel_remap")){
        const auto& map=root.at("channel_remap");
        if(!map.is_array() || map.size()!=d.count)return false;
        bool used[Capacity]{};
        std::wstring list;
        for(const auto& pin:map){
            if(!pin.is_number_unsigned())return false;
            const auto n=pin.get<std::uint64_t>();
            if(!n || n>d.count || used[n-1])return false;
            used[n-1]=true;
            if(!list.empty())list+=L',';
            list+=std::to_wstring(n);
        }
        // Explicit installation wiring in the INI supersedes the template.
        if(cfg.remap.empty())cfg.remap=std::move(list);
    }
    return true;
}

inline bool read(Settings& cfg,Layout &d) {
    // Only a regular JSON file directly under config/custom_layouts/.
    // Reject drive names, ADS, directory traversal and junctions.
    const fs::path name(cfg.layoutName);
    if(name.parent_path()!=L"custom_layouts" || name.extension()!=L".json"
        || cfg.layoutName.find_first_of(L":*?<>|\"")!=std::wstring::npos
        || cfg.layoutName.find(wchar_t{})!=std::wstring::npos)return false;
    const fs::path root=fs::canonical(fs::path(cfg.ini).parent_path());
    const fs::path path=root/name;
    if((GetFileAttributesW(path.parent_path().c_str())&FILE_ATTRIBUTE_REPARSE_POINT)
        || (GetFileAttributesW(path.c_str())&FILE_ATTRIBUTE_REPARSE_POINT)
        || !fs::is_regular_file(path) || fs::canonical(path)!=path)return false;
    const auto size=fs::file_size(path);
    if(!size || size>1024*1024)return false;
    std::string data(static_cast<std::size_t>(size),'\0');
    std::ifstream in(path,std::ios::binary);
    if(!in.read(data.data(),std::streamsize(size)) || in.peek()!=std::char_traits<char>::eof())return false;
    return decode(data,cfg,d);
}
} // namespace custom_detail

// Only used from setup on the Windows daemon. Commit both layout and
// wiring atomically on success. Leave the caller's settings untouched.
inline bool loadLayout(Settings& cfg,Layout& d,unsigned* pins) noexcept {
    if(!pins)return false;
    try{
        Settings local=cfg;
        Layout candidate{};
        unsigned map[Capacity]{};
        if(cfg.layoutName.ends_with(L".json")){
            if(!custom_detail::read(local,candidate))return false;
        }else if(!local.loadPreset(candidate))return false;
        if(!local.finalize(candidate,map))return false;
        d=candidate;
        std::copy_n(map,d.count,pins);
        return true;
    }catch(const std::exception&){return false;}
}
} // namespace spatial24
