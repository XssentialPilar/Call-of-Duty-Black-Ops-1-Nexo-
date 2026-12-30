#pragma once

// Combat Record uses two origins in the same centered menu. Only its
// info_bar rows are authored from the *outer* frame. The tabs use the
// inner frame and the selector, arrows, scrollbar and footer use center.
namespace NexoCombatRow {
inline bool member(const itemDef_s *item) {
    const char *name = item->window.name;
    return name && !I_strnicmp(name, "info_bar", 8) && (!name[8] || name[8] == '_') &&
           item->parent && item->parent->window.name &&
           !I_strnicmp(item->parent->window.name, "menu_cr_", 8) && BO1_Local();
}

inline double fromFrame(const itemDef_s *item, double x) {
    if (!member(item)) return x;
    const auto *menu = item->parent;
    for (int i = 0; i < menu->itemCount; ++i) {
        const auto *part = menu->items[i];
        if (!part || part->type != 0 || !part->window.background) continue;
        const char *material = part->window.background->info.name;
        if (!material || I_stricmp(material, "menu_mp_lobby_frame_outer")) continue;
        // rectClient excludes the menu's own slide offset. Item_Paint and
        // Menu_UpdatePosition add that later, exactly once.
        const auto &frame = part->window.rectClient;
        if (frame.w > 0 && frame.x < 0 && frame.x + frame.w > 0)
            return x + frame.x;
    }
    return x;
}

inline void caption(const itemDef_s *item, rectDef_s &ink) {
    // A native tag occupies 145 units, while the two numeric cells have
    // 100. Reserve the icon only in the tag; never shrink its hover box.
    if (item->type != 3 || ink.w < 120 || !member(item)) return;
    const char *menu = item->parent->window.name;
    const bool gun = !I_strnicmp(menu, "menu_cr_weapons_", 16) &&
                     I_strnicmp(menu, "menu_cr_weapons_equipment_", 26);
    const bool square = !I_strnicmp(menu, "menu_cr_killstreaks_", 20) ||
                        !I_strnicmp(menu, "menu_cr_weapons_equipment_", 26);
    if (!gun && !square) return;
    // Weapon sprites are mirrored (width -70 in T5). The left inset is
    // 5 for the rifle, 10 for a 32-unit killstreak icon.
    const float reserve = gun ? 75.f : 42.f;
    ink.x += reserve;
    ink.w -= reserve;
}
}
