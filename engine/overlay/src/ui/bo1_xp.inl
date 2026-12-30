// Combat Record supplies horizontal tab positions relative to the left
// edge of the inner frame, but centers its window on the screen. Adjust
// each fresh expression result before the hit rectangle is saved. Never
// add an offset to a previous frame or to a running animation.
static void BO1_CombatRect(itemDef_s *it)
{
    const auto *menu=it->parent;
    if(!menu || !menu->window.name || I_strnicmp(menu->window.name,"menu_cr_",8) ||
       !it->rectExpData || !it->rectExpData->rectXExp.filename ||
       (it->animInfo && it->animInfo->animating) || !BO1_Local())return;
    auto &r=it->window.rect;
    if(r.horzAlign!=2 || r.vertAlign!=2 || !(r.w>0 && r.h>0))return;
    if(it->type==0 || it->type==3){
        const rectDef_s *inner=nullptr;
        for(int j=0;j<menu->itemCount;++j){
            const auto *part=menu->items[j];
            if(!part || part->type!=0 || !part->window.background)continue;
            const auto *material=part->window.background->info.name;
            if(!material)continue;
            const auto &box=part->window.rect;
            if(!I_stricmp(material,"menu_mp_lobby_frame_inner"))inner=&box;
            if(inner && !I_stricmp(material,"menu_mp_tab_frame_inner") &&
               box.y==r.y && box.h==r.h && r.y+r.h==inner->y &&
               inner->x<0 && inner->w>0){
                r.x+=inner->x;
                return;
            }
        }
    }
    // Center the variable-width weapon image between its actual heading
    // and caption. The artwork itself is resolved later by the engine.
    if(it->type!=2 || I_stricmp(menu->window.name,"menu_cr_weapons_favorite_weapon"))return;
    for(int j=2;j+1<menu->itemCount;++j){
        if(menu->items[j]!=it)continue;
        const auto *box=menu->items[j-2], *title=menu->items[j-1], *caption=menu->items[j+1];
        if(!box || box->type!=2 || !title || title->type!=1 || !caption || caption->type!=1)return;
        const auto &b=box->window.rect;
        const auto &t=title->window.rect;
        const auto &c=caption->window.rect;
        if(b.x>0 && b.w>=r.w && b.y<t.y && t.y+t.h<=r.y && r.y+r.h<=c.y &&
           c.y+c.h<=b.y+b.h && t.x==c.x && t.w==c.w)
            r.x=b.x+(b.w-r.w)*.5f;
        return;
    }
}

#include "bo1_xp_footer.inl"
