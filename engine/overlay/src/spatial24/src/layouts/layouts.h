#pragma once
#include <cmath>
#include <cstdio>
#include <cstring>

namespace spatial24 {

inline constexpr unsigned Capacity=128;
struct Speaker {
    char label[24]{};
    float az{},el{};
    bool lfe{},small{};
    float radius_m=2.f,delay_ms=0.f,trim_db=0.f;
    bool invert=false;
    char role[24]{};
};
struct Layout {
    unsigned count{};
    Speaker speakers[Capacity]{};
    unsigned order{};      // zero for physical outputs
    unsigned vertical{};   // nonzero only for mixed-order Ambisonics
    bool horizontal{};     // circular harmonics
};

inline constexpr const char *presetNames[]={
    "1.0_Mono","2.0_Stereo","2.0_Binaural_HRTF","2.1","3.0_LCR","3.1",
    "4.0_Quad","4.0_LCRS","4.1","5.0","5.1","6.1","7.0","7.1",
    "5.1.2","5.1.4","7.1.2","Auro_9.1","Auro_10.1","7.1.4","5.1.6",
    "9.1.2","Auro_11.1","7.1.6","9.1.4","11.1.2","Auro_13.1","9.1.6",
    "11.1.4","7.1.8","11.1.6","9.1.8","13.1.4","11.1.8","13.1.6",
    "15.1.4","13.1.8","15.1.6","22.2_ITU_SystemH","15.1.8","13.1.10",
    "16.2.6","24.0_Dome","FOA_4ch","2OA_9ch","3OA_16ch",
    "2.0_Transaural_XTC","2.0_Crossfeed_BS2B","2.0_Matrix_PLIIx","2.1.2",
    "3.0.2","3.1.2","3.1.4","4.0.2",
    "4.1.2","4.0.4","4.1.4","6.1.4",
    "6.0_70mm_ToddAO","6.0_IMAX","7.1_SDDS","9.1.7_VoG",
    "THX_10.2","IMAX_12.0","ITU_SystemE_11ch","ITU_SystemF_12ch",
    "Sony_360RA_13ch","7.1.4.2","9.1.4.2","11.2.8.3",
    "15.1.10","17.1.8","17.1.10","19.1.8",
    "19.1.10","21.1.10","18.4.10","24.1.10",
    "24.4.10","AuroMax_32ch","Domo_Hemisferico_24ch","Domo_32ch",
    "ZKM_Kubus_43ch","SonicLab_48ch","Dolby_Atmos_Cinema_64ch","WFS_Perimeter_64ch",
    "WFS_Perimeter_128ch","4OA_25ch","5OA_36ch","6OA_49ch",
    "7OA_64ch","MOA_H3V1_8ch","MOA_H4V2_13ch","MOA_H5V3_20ch",
    "MOA_H7V3_24ch","MOA_H8V4_33ch","MOA_H9V5_44ch","2D_1OA_3ch",
    "2D_2OA_5ch","2D_3OA_7ch","2D_4OA_9ch","2D_5OA_11ch",
    "2D_6OA_13ch","2D_7OA_15ch","2D_8OA_17ch","2D_9OA_19ch",
    "2D_10OA_21ch","2D_11OA_23ch","2D_12OA_25ch","2D_13OA_27ch",
    "2D_14OA_29ch","2D_15OA_31ch","2D_16OA_33ch","2D_17OA_35ch",
    "2D_18OA_37ch","2D_19OA_39ch","2D_20OA_41ch","2D_21OA_43ch",
    "2D_22OA_45ch","2D_23OA_47ch","2D_24OA_49ch","2D_25OA_51ch",
    "2D_26OA_53ch","2D_27OA_55ch","2D_28OA_57ch","2D_29OA_59ch",
    "2D_30OA_61ch","2D_31OA_63ch"
};
inline constexpr unsigned presetCount=unsigned(sizeof(presetNames)/sizeof(*presetNames));

namespace layout_detail {
struct Builder {
    Layout &out;
    bool full=false;
    void add(const char *label,float az,float el=0.f,bool lfe=false) noexcept {
        if(out.count>=Capacity || std::strlen(label)>=sizeof(Speaker::label)){full=true;return;}
        Speaker &s=out.speakers[out.count++];
        std::memcpy(s.label,label,std::strlen(label)+1);
        s.az=az;s.el=el;s.lfe=lfe;
    }
    void pair(const char *left,const char *right,float az,float el=0.f) noexcept {
        add(left,-az,el);add(right,az,el);
    }
    void bed(unsigned width,unsigned subs) noexcept {
        pair("FL","FR",30);
        if(width==3 || width>=5)add("FC",0);
        if(subs)add(subs==1?"LFE":"LFE1",subs==1?0.f:-45.f,subs==1?0.f:-20.f,true);
        if(width==4)pair("BL","BR",135);
        if(width==5)pair("SL","SR",110);
        if(width==6){pair("SL","SR",100);add("BC",180);}
        // Preserve the Windows 7.1 channel order on the first eight outputs.
        if(width>=7){pair("BL","BR",145);pair("SL","SR",90);}
        if(width>=9)pair("FWL","FWR",60);
        if(width>=11)pair("FLC","FRC",15);
        if(width>=13)pair("BSL","BSR",117.5f);
        if(width>=15)pair("BLC","BRC",162.5f);
        if(width>=17)pair("FSL","FSR",75);
        if(width>=19)pair("FSCL","FSCR",45);
        if(width>=21)pair("SBCL","SBCR",131.25f);
        if(width>=23)pair("SSCL","SSCR",103.75f);
        if(width>=16 && !(width%2))add("BC",180);
        if(subs>=2)add("LFE2",45,-20,true);
        if(subs==4){add("LFE3",-135,0,true);add("LFE4",135,0,true);}
    }
    void height(unsigned count) noexcept {
        if(count==2)pair("TML","TMR",90,65);
        if(count>=4){pair("TFL","TFR",45,45);pair("TBL","TBR",135,45);}
        if(count>=6)pair("TSL","TSR",90,45);
        if(count>=8){add("TFC",0,45);add("TBC",180,45);}
        if(count>=10)pair("TML","TMR",90,70);
    }
    void auro(unsigned channels) noexcept {
        // Use the 5.1 + five heights + top variant for Auro 11.1.
        bed(channels==13?7:5,1);
        pair("HL","HR",30,30);
        pair("HSL","HSR",110,30);
        if(channels>=11)add("HC",0,30);
        if(channels>=10)add("TC",0,90);
    }
    void systemH() noexcept {
        // ITU-R BS.2051 System H geometry, UHDTV order (BS.2159-2 Table 2).
        pair("FL","FR",45);add("FC",0);add("LFE1",-45,-30,true);
        pair("BL","BR",135);pair("FLC","FRC",22.5f);add("BC",180);
        add("LFE2",45,-30,true);pair("SL","SR",90);
        pair("TFL","TFR",45,45);add("TFC",0,45);add("TC",0,90);
        pair("TBL","TBR",135,45);pair("TSL","TSR",90,45);add("TBC",180,45);
        add("BFC",0,-30);pair("BFL","BFR",45,-30);
    }
    void dome() noexcept {
        // Three staggered rings (10 + 8 + 5), capped by a zenith speaker.
        pair("D01","D02",18);pair("D03","D04",54);pair("D05","D06",90);
        pair("D07","D08",126);pair("D09","D10",162);
        pair("D11","D12",22.5f,30);pair("D13","D14",67.5f,30);
        pair("D15","D16",112.5f,30);pair("D17","D18",157.5f,30);
        add("D19",0,60);pair("D20","D21",72,60);pair("D22","D23",144,60);
        add("D24",0,90);
    }
    void numbered(const char *prefix,unsigned number,float az,float el=0.f,float r=2.f,bool sub=false) noexcept {
        char label[24]{};
        std::snprintf(label,sizeof(label),"%s%u",prefix,number);
        add(label,az,el,sub);
        if(!full)out.speakers[out.count-1].radius_m=r;
    }
    void ring(unsigned n,float elevation,float offset=0.f,float radius=2.f) noexcept {
        for(unsigned i=0;i<n;++i){
            const float az=360.f*float(i)/float(n)+offset;
            numbered("D",out.count+1,az>180.f?az-360.f:az,elevation,radius);
        }
    }
    // Square, side 4 m. Place sources at the midpoints of equal intervals,
    // clockwise from the front left. radius_m retains Cartesian geometry.
    void perimeter(unsigned n) noexcept {
        for(unsigned i=0;i<n;++i){
            const unsigned edge=i/(n/4);
            const float t=4.f*(float(i%(n/4))+.5f)/float(n/4)-2.f;
            const float x=edge==0?t:edge==1?2.f:edge==2?-t:-2.f;
            const float y=edge==0?2.f:edge==1?-t:edge==2?-2.f:t;
            numbered("WFS",i+1,std::atan2(x,y)*57.2957795131f,0,std::sqrt(x*x+y*y));
        }
    }
    void screen() noexcept {
        pair("FL","FR",30);add("FC",0);pair("FLC","FRC",15);
    }
    // Nominal room templates. Physical placement, calibration and channel
    // permutation should be supplied by the operator for a specific venue.
    void cinema() noexcept {
        screen();
        for(unsigned i=0;i<11;++i){
            const float az=52.f+12.f*float(i);
            numbered("LS",i+1,-az);numbered("RS",i+1,az);
        }
        for(unsigned i=0;i<12;++i){
            const float y=7.f-14.f*float(i)/11.f;
            const float az=std::atan2(2.5f,y)*57.2957795131f;
            const float el=std::atan2(4.f,std::sqrt(6.25f+y*y))*57.2957795131f;
            const float r=std::sqrt(22.25f+y*y);
            numbered("LT",i+1,-az,el,r);numbered("RT",i+1,az,el,r);
        }
        for(unsigned i=0;i<4;++i)numbered("LFE",i+1,-30.f+20.f*float(i),0,2.f,true);
        add("LFE_SL",-110,0,true);add("LFE_SR",110,0,true);
        for(unsigned i=0;i<7;++i)numbered("AUX",i+1,45.f*(float(i)-3.f),20.f);
    }
    void ambix(unsigned order,unsigned vertical=0,bool horizontal=false) noexcept {
        out.order=order;
        out.vertical=vertical;out.horizontal=horizontal;
        for(unsigned l=0;l<=order;++l){
            const unsigned start=l*l;
            numbered("ACN",start,0);
            if(!l)continue;
            if(!horizontal && (!vertical || l<=vertical))
                for(unsigned j=1;j<2*l;++j)numbered("ACN",start+j,0);
            numbered("ACN",start+2*l,0);
        }
    }
};
inline unsigned number(const char *&s) noexcept {
    unsigned n=0;
    while(*s>='0' && *s<='9'){n=10*n+unsigned(*s-'0');++s;}
    return n;
}
} // namespace layout_detail

inline bool preset(const char *name,Layout &out) noexcept {
    out={};
    if(!name)return false;
    // Whitelist exact identifiers before parsing any numeric components.
    bool known=false;
    for(auto id:presetNames)if(std::strcmp(name,id)==0){known=true;break;}
    if(!known)return false;
    layout_detail::Builder d{out};
    auto is=[name](const char *id){return std::strcmp(name,id)==0;};
    if(is("1.0_Mono"))d.add("FC",0);
    else if(is("2.0_Binaural_HRTF"))d.pair("FL","FR",90);
    else if(is("4.0_LCRS")){d.bed(3,0);d.add("BC",180);}
    else if(is("22.2_ITU_SystemH"))d.systemH();
    else if(is("24.0_Dome") || is("Domo_Hemisferico_24ch"))d.dome();
    else if(is("6.0_70mm_ToddAO")){d.screen();d.add("BC",180);}
    else if(is("6.0_IMAX") || is("IMAX_12.0")){
        d.bed(5,0);d.add("HC",0,30);
        if(is("IMAX_12.0")){d.pair("BL","BR",150);d.height(4);}
    }
    else if(is("7.1_SDDS")){d.screen();d.add("LFE",0,0,true);d.pair("SL","SR",110);}
    else if(is("THX_10.2")){
        d.bed(5,2);d.pair("FWL","FWR",60);d.add("BC",180);d.pair("HL","HR",30,45);
    }
    else if(is("ITU_SystemE_11ch")){
        d.bed(5,1);d.pair("TFL","TFR",30,30);d.pair("TBL","TBR",110,30);d.add("BFC",0,-30);
    }
    else if(is("ITU_SystemF_12ch")){
        d.bed(7,2);d.pair("HL","HR",45,30);d.add("CH",180,65);
    }
    else if(is("Sony_360RA_13ch")){
        d.bed(5,0);d.pair("HL","HR",30,45);d.add("HC",0,45);d.pair("HSL","HSR",110,45);
        d.pair("BFL","BFR",30,-30);d.add("BFC",0,-30);
    }
    else if(is("AuroMax_32ch")){d.bed(15,2);d.ring(10,30);d.ring(4,60,45);d.add("TC",0,90);}
    else if(is("Domo_32ch")){d.ring(12,0);d.ring(10,25,18);d.ring(6,50);d.ring(3,70);d.add("TC",0,90);}
    else if(is("ZKM_Kubus_43ch")){
        d.ring(14,0);d.ring(14,20,180.f/14.f);d.ring(8,40);d.ring(6,65,30);d.add("TC",0,90);
    }
    else if(is("SonicLab_48ch")){
        d.ring(8,-45,22.5f);d.ring(16,0);d.ring(16,30,11.25f);d.ring(8,60,22.5f);
    }
    else if(is("Dolby_Atmos_Cinema_64ch"))d.cinema();
    else if(is("WFS_Perimeter_64ch") || is("WFS_Perimeter_128ch"))d.perimeter(is("WFS_Perimeter_64ch")?64:128);
    else if(is("FOA_4ch"))d.ambix(1);
    else if(!std::strncmp(name,"2D_",3)){
        name+=3;d.ambix(layout_detail::number(name),0,true);
    }
    else if(!std::strncmp(name,"MOA_H",5)){
        name+=5;const unsigned order=layout_detail::number(name);
        ++name;d.ambix(order,layout_detail::number(name));
    }
    else if(!std::strncmp(name+1,"OA_",3))d.ambix(layout_detail::number(name));
    else if(!std::strncmp(name,"Auro_",5)){
        name+=5;d.auro(layout_detail::number(name));
    }else{
        const unsigned width=layout_detail::number(name);
        ++name;
        const unsigned subs=layout_detail::number(name);
        d.bed(width,subs);
        if(*name=='.'){
            ++name;const unsigned top=layout_detail::number(name);
            d.height(top);if(top==7)d.add("TC",0,90);
        }
        if(*name=='.'){
            ++name;const unsigned bottom=layout_detail::number(name);
            d.pair("BFL","BFR",30,-30);if(bottom==3)d.add("BFC",0,-30);
        }
    }
    if(d.full || !out.count){out={};return false;}
    bool hasSub=false;
    for(unsigned i=0;i<out.count;++i)hasSub|=out.speakers[i].lfe;
    if(hasSub)for(unsigned i=0;i<out.count;++i)out.speakers[i].small=!out.speakers[i].lfe;
    return true;
}

} // namespace spatial24
