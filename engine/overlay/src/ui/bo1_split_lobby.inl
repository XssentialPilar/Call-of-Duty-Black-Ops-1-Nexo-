#include "bo1_lobby_metrics.h"
// A split lobby owns copies of the stock items. Keep their native actions,
// focus scripts, localization and child menus, including Edit Game Options.
static float splitRightEdge()
{
    const float halfWidth = scrPlaceFull.realViewportSize[0] * scrPlaceFull.scaleRealToVirtual[0] * .5f;
    return (std::min)(380.f, halfWidth - 26.f);
}

static constexpr float mpActionX=-261.5f;
static constexpr float mpActionY(int row) {
    // Preserve MP's section breaks before the map and class groups.
    return 72.f+LobbyMetrics::actionStep*row+(row>=1?10.f:0.f)+(row>=4?11.f:0.f);
}

static void splitLayout(LobbyCopy &copy,bool lan)
{
    if (copy.items.empty()) return;
    const float right = splitRightEdge();
    std::vector<itemDef_s *> main, settings;
    std::vector<itemDef_s *> options[3];
    bool hasStart=false,hasRules=false;
    for(auto *it:copy.items) {
        hasStart |= HasAction(it,"StartListenServer");
        hasRules |= HasAction(it,"open custom_game_create");
    }
    if (!hasStart || !hasRules) return;
    if (std::none_of(copy.items.begin(),copy.items.end(),[](auto *it){return HasAction(it,"open openblops_bot_settings");})) return; // Unknown modded lobby.
    for(auto *it:copy.items) {
        auto &r=it->window.rectClient;
        const auto *name=it->window.name;
        auto pos=[&](float x,float y) {
            r.x=x; r.y=y-240; r.horzAlign=2; r.vertAlign=2;
            it->window.rect=r;
            it->rectExpData=nullptr;
            it->animInfo=nullptr;
        };
        auto *text=Item_IsTextDefType(it) ? it->typeData.textDef : nullptr;
        if (Named(name,"ticker") || Named(name,"tickerHeaderText") || Named(name,"tickerBackground")) continue;
        if (text && (Named(text->text,"@PLATFORM_PARTY_INVITE") || Named(text->text,"@PLATFORM_BACK"))) {
            const bool back=Named(text->text,"@PLATFORM_BACK");
            if(!back && lan && NexoLan::Ice::sharedHost())continue;
            auto *font=UI_GetFontHandle(&scrPlaceFull,0,text->textscale);
            const char *msg=UI_SafeTranslateString(text->text+1);
            r.w=font?float(UI_TextWidth(msg,0,font,text->textscale))+10.f:60.f;
            pos(back?-274:right-r.w,430);
        }
        else if (r.x==-258 && r.w==180 && r.h==17) {
            // Move all layers of a row as a unit, not just the text.
            const int old=int(r.y);
            if (text) {
                // The native renderer otherwise applies a second vertical
                // adjustment based on the old font's ascent.
                text->textAlignMode=0;
                text->textalignx=LobbyMetrics::actionInset;
                text->textaligny=LobbyMetrics::actionBaseline;
                text->textscale=LobbyMetrics::actionScale;
            }
            r.w=-80.f-mpActionX;
            r.h=LobbyMetrics::actionHeight;
            // Remove server setup, its hit tests and focus targets only in this copy.
            if (old==113) continue;
            if (old==174 || old==191 || old==96) {
                const int row=old==174?0:old==96?1:2;
                if(lan && old==174){
                    // Host-only copy. The inherited Server Settings gates
                    // do not describe a NEXO room, especially after re-entry.
                    it->visibleExp={};it->forecolorAExp={};
                    it->showBits=0;it->hideBits=~0ULL;
                    it->dvarTest=it->enableDvar=nullptr;it->dvarFlags=0;
                    if(it->type==3 && HasAction(it,"open openblops_bot_settings"))
                        it->window.staticFlags&=~0x100000;
                }
                if (old==96) {
                    copy.copies.emplace_back();
                    CopyItem(copy.copies.back(),it,&copy.menu,0);
                    auto *rules=&copy.copies.back().item;
                    auto &ruleRect=rules->window.rectClient;
                    ruleRect.x=mpActionX; ruleRect.y=mpActionY(row)-240; ruleRect.horzAlign=ruleRect.vertAlign=2;
                    rules->window.rect=ruleRect;
                    rules->animInfo=nullptr; rules->rectExpData=nullptr;
                    options[row].push_back(rules);
                } else {
                    pos(mpActionX,mpActionY(row));
                    options[row].push_back(it);
                    continue;
                }
            }
            const int row=old==35?0:old==62?1:old==79?2:old==96?3:old==140?4:5;
            pos(mpActionX,mpActionY(row));
            main.push_back(it);
            continue;
        } else if (r.x==-78 && r.y>=140 && r.y<=159) {
            const bool last=r.y>=157;
            pos(-80,mpActionY(last?5:4)+(r.y-(last?157:140)));
            main.push_back(it);
            continue;
        } else if (r.x==-266 && r.w==180 && r.h==30) {
            pos(-271,37);
            if (text) {
                text->text=lan && NexoLan::Ice::active()?"NEXO P2P":lan?"@PLATFORM_SYSTEM_LINK":"@MENU_SPLIT_SCREEN_CAPS";
                text->textExpData=nullptr;
                text->textscale=.62f;
            }
        } else if (r.x==-295 && r.w==183) pos(-273,287);
        else if (r.x==-216 && r.w==96) pos(-194,385);
        else if (r.x==-303 && r.w==183) pos(-281,403);
        else if (r.x==-274 && r.h==11) pos(-274,248);
        else if (r.x==-264 && r.w==169) pos(-264,247);
        else if (r.vertAlign==1 && (r.y==7 || r.y==19) && (r.h==364 || r.h==3 || r.h==12)) {
            // Use one frame in both 4:3 and widescreen. The original assets
            // have alternative corner sets gated by aspect ratio.
            if (r.y==19) r.h=367;
            pos(r.x< -60 ? r.x-2 : right - (r.h==3 ? 12 : r.w), r.y==7?44:56);
        }
        main.push_back(it);
        settings.push_back(it);
    }
    if (options[0].empty() || options[1].empty()) return;
    for(auto &group:options) settings.insert(settings.end(),group.begin(),group.end());
    auto material=[](const char *key) {
        return DB_FindXAssetHeader(ASSET_TYPE_MATERIAL,const_cast<char *>(key),false,0).material;
    };
    copy.bar=material("menu_mp_bar_shadow");
    copy.items.swap(main);
    copy.settings.swap(settings);
}

static bool splitPage(UiContext *dc,bool settings)
{
    if (!splitLobby || splitLobby->settings.empty() || splitLobby->editing==settings) return false;
    auto &copy=*splitLobby;
    Menu_ClearFocus(0,dc,&copy.menu);
    copy.editing=settings;
    auto &items=settings?copy.settings:copy.items;
    copy.menu.items=items.data();
    copy.menu.itemCount=int(items.size());
    copy.menu.cursorItem[0]=-1;
    const bool bots=settings && std::any_of(items.begin(),items.end(),
        [](auto *it){return HasAction(it,"open openblops_bot_settings");});
    for(auto *item:items)
        if(HasAction(item,bots?"open openblops_bot_settings":"open custom_game_create")){
            Item_SetFocus(0,dc,item,dc->cursor.x,dc->cursor.y);
            break;
        }
    return true;
}
