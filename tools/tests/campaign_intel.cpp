// Campaign INTEL state and rendering geometry without D3D or a profile.
#include "../../engine/overlay/src/ui/bo1_intel.h"
#include <cassert>
#include <string>

using namespace bo1intel;

int main() {
    assert(!lookup(nullptr) && !lookup("") && !lookup("../cuba_intel"));
    assert(!validFlags(nullptr) && !validFlags("") && !validFlags("1111"));
    std::string flags(49,'0');
    assert(validFlags(flags.c_str()));
    assert(!validFlags((flags+"0").c_str()));
    flags[48]='2';
    assert(!pieces(&files[0],flags.c_str()) && !validFlags(flags.c_str()));
    flags[48]='0';
    assert(lookup("vorkuta_intel")->first==4);
    assert(lookup("wmd_intel")->first==25);
    assert(lookup("fullahead_intel")->first==31);
    assert(lookup("creek_1_intel")->first==19);
    assert(lookup("underwaterbase_intel")->first==40);
    for(int slot=1;slot<=49;++slot){
        flags[slot-1]='1';
        int matches=0;
        for(const File &f:files){
            assert(lookup(f.name)==&f && f.first>=1 && f.first<=40);
            const bool here=slot>=f.first && slot<f.first+3;
            matches+=here;
            assert(pieces(&f,flags.c_str())==(here?1u<<(slot-f.first):0u));
            assert(!std::strcmp(countLabel(f.name,flags.c_str()),here?"1/3":"0/3"));
        }
        assert(matches==(slot<=42));
        flags[slot-1]='0';
    }
    flags.assign(49,'1');
    for(const File &f:files){
        assert(pieces(&f,flags.c_str())==7);
        assert(!std::strcmp(countLabel(f.name,flags.c_str()),"3/3"));
    }

    const char *row[]={"cuba_intel","1","20","60","180","46","65","0.5","0.12","1"};
    Redactions masks;
    auto cell=[&](int i,int j){
        const char *groups[]={"1","2","3"};
        return j==1?groups[i]:row[j];
    };
    assert(masks.load(files[0],10,3,cell));
    assert(masks.count==3 && masks.rows[1].bit==2 && masks.rows[1].height==19);
    assert(!masks.load(files[0],10,2,cell) && !masks.count);
    assert(!masks.load(files[1],10,3,cell));
    assert(!masks.load(files[0],9,3,cell));
    assert(!masks.load(files[0],10,Redactions::capacity+1,cell));
    for(auto invalid:{"-1","", "not a coordinate","2200","20","12.5"}){
        row[4]=invalid;
        assert(!masks.load(files[0],10,3,cell));
    }
    row[4]="180";
    row[8]="0,12";
    assert(!masks.load(files[0],10,3,cell));
    row[8]=nullptr;
    assert(!masks.load(files[0],10,3,cell));
    const char *outliers[][10]={
        {"hue_city_intel","3","794","927","1262","910","9313","0","0","0"},
        {"wmd_intel","1","178","865","55","848","862","0","0","0"},
        {"pow_intel","3","248","894","440","899","829","0","0","0"}
    };
    for(const auto &values:outliers){
        Strip strip{};
        const File *file=lookup(values[0]);
        assert(file && decode(*file,values,strip));
        assert(strip.right>strip.x && strip.right<=2048);
        assert(strip.height>0 && strip.y+strip.height<=1024 && strip.top+strip.height<=1024);
    }
    for(float w:{1280.f,1920.f,3440.f,5120.f}){
        const float h=1080.f;
        View v;
        const auto fit=v.fit(w,h);
        assert(fit.w<=w && fit.h<=.90f*h && fit.w==fit.h*2);
        v.adjust(999.f);
        assert(v.zoom==5.f);
        for(float dx:{-100.f,100.f})for(float dy:{-100.f,100.f}){
            v.dx=dx; v.dy=dy;
            const auto zoom=v.fit(w,h);
            assert(zoom.w==zoom.h*2 && zoom.x<=.01f && zoom.y<=.01f);
            assert(zoom.x+zoom.w>=w-.01f && zoom.y+zoom.h>=.90f*h-.01f);
        }
        v.adjust(-999.f);
        assert(v.zoom==1 && v.dx==0 && v.dy==0);
    }
}
