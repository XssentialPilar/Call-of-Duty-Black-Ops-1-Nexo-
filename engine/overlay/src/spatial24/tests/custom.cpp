#include "../src/common/custom.h"
#include <cstdio>
#include <cstdlib>
using namespace spatial24;
namespace {
void check(bool ok,const char *text){
    if(ok)return;
    std::fprintf(stderr,"custom layout: %s\n",text);
    std::exit(1);
}
bool parse(std::string json) {
    Settings cfg;
    Layout d{};
    unsigned pins[Capacity]{};
    try{
        return custom_detail::decode(json,cfg,d) && cfg.finalize(d,pins);
    }catch(const std::exception&){return false;}
}
}
int main() {
    namespace fs=std::filesystem;
    Settings cfg;
    const auto base=fs::absolute(fs::path(__FILE__)).parent_path().parent_path()/"config";
    cfg.ini=(base/"bo1_spatial_master.ini").wstring();
    unsigned pins[Capacity]{};
    Layout d{};
    cfg.layoutName=L"5.1";
    check(loadLayout(cfg,d,pins) && d.count==6,"built-in");
    struct Template {const wchar_t *name;const char *presetName;};
    for(const Template &t:{
        Template{L"22_2.json","22.2_ITU_SystemH"},
        Template{L"24_1_10.json","24.1.10"},
        Template{L"atmos_cinema_64.json","Dolby_Atmos_Cinema_64ch"},
        Template{L"wfs_128.json","WFS_Perimeter_128ch"}}){
        cfg.layoutName=std::wstring(L"custom_layouts/")+t.name;
        check(loadLayout(cfg,d,pins),t.presetName);
        Layout source{};
        check(preset(t.presetName,source) && source.count==d.count,"template count");
        for(unsigned i=0;i<d.count;++i){
            const auto& s=source.speakers[i];const auto& j=d.speakers[i];
            check(pins[i]==i && std::strcmp(s.label,j.label)==0 && s.lfe==j.lfe && s.small==j.small &&
                std::fabs(s.az-j.az)<.0001f && std::fabs(s.el-j.el)<.0001f &&
                std::fabs(s.radius_m-j.radius_m)<.0001f,"template mismatch");
        }
    }
    cfg.layoutName=L"custom_layouts/../custom_layouts/22_2.json";
    check(!loadLayout(cfg,d,pins) && d.count==128,"traversal mutated layout");
    cfg.layoutName=(base/L"custom_layouts/22_2.json").wstring();
    check(!loadLayout(cfg,d,pins),"absolute path");
    cfg.layoutName=L"custom_layouts\\22_2.json";cfg.remap=L"1,1";
    check(!loadLayout(cfg,d,pins),"invalid INI pins");
    cfg.layoutName=L"2.0_Stereo";cfg.remap=L"2,1";
    check(loadLayout(cfg,d,pins) && pins[0]==1 && pins[1]==0,"INI remap");
    const std::string stereo=R"({"speakers":[{"label":"L","az":30,"el":0},{"label":"R","azimuth_deg":-30,"elevation_deg":0}],"channel_remap":[2,1]})";
    cfg.remap.clear();d={};
    check(custom_detail::decode(stereo,cfg,d) && cfg.finalize(d,pins) && pins[0]==1 && pins[1]==0
        && d.speakers[0].az==-30 && d.speakers[1].az==30,"JSON remap and orientation");
    for(const char *bad:{"", "{}",R"({"speakers":[]})",
         R"({"speakers":[{"label":"L","az":0,"el":0,"el":0}]})",
         R"({"speakers":[{"label":"L","az":0,"el":0,"small":"true"}]})",
         R"({"speakers":[{"label":"L","az":0,"el":0,"trim_db":20}]})",
         R"({"speakers":[{"label":"L","az":0,"el":0,"delay_ms":201}]})",
         R"({"speakers":[{"label":"L","az":0,"el":0,"radius_m":0}]})",
         R"({"speakers":[{"label":"L","az":0,"el":0,"lfe":true}]})",
         R"({"speakers":[{"label":"L","az":0,"el":0},{"label":"l","az":1,"el":0}]})",
         R"({"speakers":[{"label":"L","az":0,"el":0},{"label":"R","az":0,"el":0}]})",
         R"({"speakers":[{"label":"L","az":0,"el":0}],"channel_remap":[0]})",
         R"({"speakers":[{"label":"L","az":0,"el":0}],"channel_remap":[2]})",
         R"({"speakers":[{"label":"L","az":0,"el":0,"other":null}]})",
         R"({"speakers":[{"label":"L","az":0,"el":95}]})"})check(!parse(bad),"invalid JSON accepted");
    std::puts("PASS custom layout loader and 4 templates");
}
