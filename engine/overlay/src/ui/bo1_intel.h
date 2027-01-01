#pragma once
#include <algorithm>
#include <cmath>
#include <cstring>

namespace bo1intel {
// The retail script assigns three consecutive flags per file. Its order
// differs from the menu (fullahead), and the two WMD scenes share a file.
struct File { const char *name; const char *table; int first; };
#define BO1_INTEL_FILE(name, first) {name "_intel", name "_intel_redact.csv", first}
inline constexpr File files[] = {
    BO1_INTEL_FILE("cuba",1), BO1_INTEL_FILE("vorkuta",4),
    BO1_INTEL_FILE("flashpoint",7), BO1_INTEL_FILE("khe_sanh",10),
    BO1_INTEL_FILE("hue_city",13), BO1_INTEL_FILE("kowloon",16),
    BO1_INTEL_FILE("creek_1",19), BO1_INTEL_FILE("river",22),
    BO1_INTEL_FILE("wmd",25), BO1_INTEL_FILE("pow",28),
    BO1_INTEL_FILE("fullahead",31), BO1_INTEL_FILE("rebirth",34),
    BO1_INTEL_FILE("int_escape",37), BO1_INTEL_FILE("underwaterbase",40)
};
#undef BO1_INTEL_FILE

inline const File *lookup(const char *name) {
    if(name) for(const auto &f:files) if(!std::strcmp(name,f.name))return &f;
    return nullptr;
}
inline bool validFlags(const char *flags) {
    if(!flags)return false;
    for(int i=0;i<49;++i)if(flags[i]!='0' && flags[i]!='1')return false;
    return flags[49]==0;
}
inline unsigned pieces(const File *file,const char *flags) {
    if(!file || !validFlags(flags))return 0;
    unsigned mask=0;
    for(int i=0;i<3;++i)if(flags[file->first-1+i]=='1')mask|=1u<<i;
    return mask;
}
inline const char *countLabel(const char *name,const char *flags) {
    constexpr const char *labels[]={"0/3","1/3","1/3","2/3","1/3","2/3","2/3","3/3"};
    return labels[pieces(lookup(name),flags)];
}

// The native table stores the two ends of the top edge and the bottom
// ordinate at its right end in the 2048 x 1024 document coordinate system.
struct Strip {
    float x,y,right,top,height;
    float rgba[4];
    unsigned bit;
};
inline int coordinate(const char *s) {
    if(!s || !*s)return -1;
    int n=0;
    for(int i=0;s[i];++i){
        if(i==4 || s[i]<'0' || s[i]>'9')return -1;
        n=n*10+(s[i]-'0');
    }
    return n;
}
inline bool colorChannel(const char *s,float &out) {
    // Parse the asset's dot decimal independently of the Windows locale.
    if(!s || (*s!='0' && *s!='1'))return false;
    out=float(*s++-'0');
    if(!*s)return true;
    if(*s++!='.' || !*s)return false;
    float fraction=.1f;
    for(int n=0;*s;++n,++s){
        if(n==7 || *s<'0' || *s>'9')return false;
        out+=float(*s-'0')*fraction;
        fraction*=.1f;
    }
    return out<=1.f;
}
inline bool decode(const File &file,const char *const *cells,Strip &out) {
    if(!cells || !cells[0] || std::strcmp(file.name,cells[0]))return false;
    const int group=coordinate(cells[1]);
    int x=coordinate(cells[2]),y=coordinate(cells[3]);
    int right=coordinate(cells[4]),top=coordinate(cells[5]),bottom=coordinate(cells[6]);
    // Three outlying coordinates in the PC tables. Keep their masks local
    // to these exact rows, and reject any other unusable geometry.
    if(file.first==13 && x==794 && y==927 && right==1262 && top==910 && bottom==9313)bottom=933;
    if(file.first==25 && x==178 && y==865 && right==55 && top==848 && bottom==862)right=555;
    if(file.first==28 && x==248 && y==894 && right==440 && top==899 && bottom==829)bottom=929;
    if(group<1 || group>3 || x<0 || x>=right || right>2048 || y<0 || top<0 ||
       bottom<=top || bottom>1024 || y+bottom-top>1024)return false;
    for(int i=0;i<3;++i)if(!colorChannel(cells[7+i],out.rgba[i]))return false;
    out.rgba[3]=1.f;
    out.bit=1u<<(group-1);
    out.x=float(x);
    out.y=float(y);
    out.right=float(right);
    out.top=float(top);
    out.height=float(bottom-top);
    return true;
}
struct Redactions {
    static constexpr int capacity=192;
    Strip rows[capacity]{};
    int count=0;
    template<class Cell>
    bool load(const File &file,int columns,int total,Cell cell) {
        count=0;
        if(columns!=10 || total<=0 || total>capacity)return false;
        unsigned groups=0;
        for(int i=0;i<total;++i){
            const char *values[10];
            for(int j=0;j<10;++j)values[j]=cell(i,j);
            if(!decode(file,values,rows[i]))return false;
            groups|=rows[i].bit;
        }
        if(groups!=7)return false;
        count=total;
        return true;
    }
};
struct Rect {float x,y,w,h;};
struct View {
    float zoom=1.f, dx=0, dy=0;
    void adjust(float step) {
        zoom=std::clamp(zoom+step,1.f,5.f);
        if(zoom<=1.f)dx=dy=0;
    }
    // Offsets are fractions of the viewport so resize and ultrawide keep
    // a square source pixel. The footer belongs to the original menu.
    Rect fit(float w,float h) {
        const float body=h*.90f;
        const float mh=(std::min)(body,w*.5f)*zoom;
        const float mw=2.f*mh;
        const float mx=(std::max)(0.f,(mw-w)*.5f/w);
        const float my=(std::max)(0.f,(mh-body)*.5f/h);
        dx=std::clamp(dx,-mx,mx);
        dy=std::clamp(dy,-my,my);
        return {(w-mw)*.5f+dx*w,(body-mh)*.5f+dy*h,mw,mh};
    }
};
}
