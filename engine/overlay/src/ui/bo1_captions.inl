// Keep the T5 multi-choice widget, its animation, layout and focus navigation.
// Work on private layers so reloads can discard the original fastfile unchanged.
namespace {
struct CaptionRow {
    ItemCopy part[5];
    std::vector<expressionRpn> condition[5];
    GenericEventScript enter{},leave{};
    GenericEventHandler focus{},blur{};
};
struct CaptionPanel {
    std::vector<itemDef_s*> items;
    std::list<ItemCopy> moved;
    CaptionRow captions[3];
};
static std::list<CaptionPanel> captionPanels;
static void setupCaptions(menuDef_t *menu) {
    if(!Named(menu->window.name,"options_game"))return;
    int original=-1,pattern=-1;
    for(int i=0;i<menu->itemCount;++i) {
        auto *it=menu->items[i];
        if(Named(it->dvar,"cg_subtitleNames")) return;
        if(it->type!=10) continue;
        if(Named(it->dvar,"cg_subtitles")) original=i;
        if(Named(it->dvar,"hud_enable")) pattern=i;
    }
    if(original<4 || pattern<=original+4) return;
    const int roles[5]={0,0,1,1,10};
    for(int i=0;i<5;i++) if(menu->items[pattern-4+i]->type!=roles[i] ||
                            menu->items[original-4+i]->type!=roles[i]) return;
    const auto &top=menu->items[original]->window.rectClient;
    const float pitch=menu->items[original+1]->window.rectClient.y-top.y;
    if(pitch<=0 || pitch>40)return;
    auto &panel=captionPanels.emplace_back();
    panel.items.assign(menu->items,menu->items+original-4);
    for(int k=0;k<3;k++){
        auto &row=panel.captions[k];
        const auto *group=k==2?"bo1_movies":k?"bo1_names":"bo1_subtitles";
        row.enter.action=k==2?
            "play uin_navigation_over ; setLocalVarInt ui_highlight 27 ; setLocalVarString ui_choicegroup \"\" ; execnow ui_animate options_game bo1_movies highlightOn 0 ;":k?
            "play uin_navigation_over ; setLocalVarInt ui_highlight 26 ; setLocalVarString ui_choicegroup \"\" ; execnow ui_animate options_game bo1_names highlightOn 0 ;":
            "play uin_navigation_over ; setLocalVarInt ui_highlight 25 ; setLocalVarString ui_choicegroup \"\" ; execnow ui_animate options_game bo1_subtitles highlightOn 0 ;";
        row.leave.action=k==2?
            "setLocalVarInt ui_highlight 0 ; execnow ui_animate options_game bo1_movies highlightOff 0 ;":k?
            "setLocalVarInt ui_highlight 0 ; execnow ui_animate options_game bo1_names highlightOff 0 ;":
            "setLocalVarInt ui_highlight 0 ; execnow ui_animate options_game bo1_subtitles highlightOff 0 ;";
        row.focus.name="onFocus";row.focus.eventScript=&row.enter;row.focus.next=&row.blur;
        row.blur.name="leaveFocus";row.blur.eventScript=&row.leave;
        for(int j=0;j<5;j++){
            auto *source=menu->items[pattern-4+j];
            auto &copy=row.part[j];
            CopyItem(copy,source,menu,top.y+k*pitch-source->window.rectClient.y);
            auto &it=copy.item;
            if(it.window.name && *it.window.name)it.window.name=group;
            if(it.type==1){
                copy.text.textExpData=nullptr;
                copy.text.text=k==2?"SKIP CINEMATICS":k?"SPEAKER NAMES":"SUBTITLES";
            }
            if(it.type==10){
                it.dvar=k==2?"com_skipMovies":k?"cg_subtitleNames":"cg_subtitles";
                it.onEvent=&row.focus;
            }
            auto &exp=it.visibleExp;
            if(exp.rpn && exp.numRpn>0) {
                auto &terms=row.condition[j];
                terms.assign(exp.rpn,exp.rpn+exp.numRpn);
                exp.rpn=terms.data();
                for(auto &term:terms) if(!term.type) {
                    auto &c=term.data.constant;
                    if(c.dataType==VAL_STRING && Named(c.internals.string,"ui_multiplayer"))
                        c.internals.string="bo1_captionOptions";
                    if(c.dataType==VAL_INT && c.internals.intVal==22)c.internals.intVal=25+k;
                }
            }
            panel.items.push_back(&it);
        }
    }
    for(int n=original+1;n<menu->itemCount;++n) {
        auto &copy=panel.moved.emplace_back();
        CopyItem(copy,menu->items[n],menu,n>=pattern-4?pitch*3:pitch*2);
        panel.items.push_back(&copy.item);
    }
    menu->items=panel.items.data();
    menu->itemCount=static_cast<int>(panel.items.size());
}
}
