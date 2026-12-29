#pragma once
#include <algorithm>
#include <cmath>
namespace NexoActionRow {
// Coordinates are in viewport pixels. Keep each original edge (or centre)
// as long as it is compatible with the other buttons and the safe area.
struct Cell {
    float origin,width,desired,fixed,pivot;
    float left=0,length=0;
};
inline bool solve(Cell *row,int count,float low,float high,float gap){
    if(!row || count<1 || !std::isfinite(low) || !std::isfinite(high) ||
       !std::isfinite(gap) || high<=low || gap<0)return false;
    const float free=high-low-gap*(count-1);
    if(free<=0)return false;
    float preferred=0,needed=0,reserved=0;
    for(int i=0;i<count;++i){
        const auto &c=row[i];
        if(!std::isfinite(c.origin+c.width+c.desired+c.fixed+c.pivot) ||
           c.width<=0 || c.fixed<0 || c.desired<c.fixed || c.pivot<0 || c.pivot>1)return false;
        preferred+=(std::max)(c.width,c.desired);
        needed+=c.desired;
        reserved+=c.fixed;
    }
    if(!std::isfinite(preferred) || reserved>=free)return false;
    // Collapse unused space first, then reduce only text. The icon, stroke,
    // inner padding and the separator never have to share the text budget.
    const float spare=preferred>needed?(std::clamp)((free-needed)/(preferred-needed),0.f,1.f):0.f;
    const float content=needed>reserved?(std::min)(1.f,(free-reserved)/(needed-reserved)):1.f;
    float cursor=low;
    for(int i=0;i<count;++i){
        auto &c=row[i];
        c.length=c.fixed+(c.desired-c.fixed)*content+(std::max)(0.f,c.width-c.desired)*spare;
        const float start=c.origin+c.pivot*(c.width-c.length);
        c.left=(std::max)(cursor,start);
        cursor=c.left+c.length+gap;
    }
    cursor=high;
    for(int i=count-1;i>=0;--i){
        auto &c=row[i];
        c.left=(std::min)(c.left,cursor-c.length);
        cursor=c.left-gap;
    }
    return row->left>=low-.01f;
}
}
