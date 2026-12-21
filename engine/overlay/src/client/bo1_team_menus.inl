// The retail PC menu format has only one cursor, dynamicFlags and textRect.
// Give each guest its own mutable instances of just the in-match selectors.
// Scripts, materials, expression trees and strings remain the native assets.
#include <ui/ui_utils.h>
#include <ui/ui_localvars.h>
#include <memory>
#include <vector>

static const char *const splitSelectors[] = {
    "team_marinesopfor", "class", "class_marines", "class_opfor",
    "changeclass", "changeclass_offline", "changeclass_barebones", "changeclass_custom"
};
static bool SplitSelector(const char *name)
{
    if (name)
        for (const char *candidate : splitSelectors)
            if (!I_stricmp(name, candidate)) return true;
    return false;
}

struct SeatMenuItem
{
    itemDef_s item{};
    textDef_s text{};
    focusItemDef_s focus{};
    std::unique_ptr<listBoxDef_s> list;
    std::unique_ptr<UIAnimInfo> animation;
    std::vector<animParamsDef_t> states;
    std::vector<animParamsDef_t *> statePtrs;

    void copy(const itemDef_s &source, menuDef_t *parent)
    {
        item = source;
        item.parent = parent;
        item.window.dynamicFlags[0] &= ~(1 | 2 | 64); // hover, focus, hover text
        if (item.animInfo)
        {
            animation.reset(new UIAnimInfo(*item.animInfo));
            item.animInfo = animation.get();
            animation->animating = 0;
            const int n = animation->animStateCount;
            states.resize(n);
            statePtrs.resize(n);
            for (int i = 0; i < n; ++i)
            {
                states[i] = *animation->animStates[i];
                statePtrs[i] = &states[i];
            }
            animation->animStates = statePtrs.data();
        }
        if (Item_IsTextDefType(&item) && item.typeData.textDef)
        {
            text = *item.typeData.textDef;
            item.typeData.textDef = &text;
            text.textRect[0] = {};
            if (Item_IsFocusDefType(&item) && text.textTypeData.focusItemDef)
            {
                focus = *text.textTypeData.focusItemDef;
                text.textTypeData.focusItemDef = &focus;
                if (item.dataType == 4 && focus.focusTypeData.listBox)
                {
                    list.reset(new listBoxDef_s(*focus.focusTypeData.listBox));
                    focus.focusTypeData.listBox = list.get();
                }
            }
        }
        else if (item.dataType == 21 && item.typeData.blankButtonDef)
        {
            focus = *item.typeData.blankButtonDef;
            item.typeData.blankButtonDef = &focus;
        }
    }
};

static bool HostOnlyAction(const itemDef_s &item)
{
    for (const auto *event = item.onEvent; event; event = event->next)
        if (event->name && !I_stricmp(event->name, "action"))
            for (const auto *script = event->eventScript; script; script = script->next)
                if (script->action && (std::strstr(script->action, "options_new_pc")
                    || std::strstr(script->action, "popup_endgame")
                    || std::strstr(script->action, "popup_leavegame")))
                    return true;
    return false;
}

struct SeatMenu
{
    menuDef_t menu{};
    std::vector<SeatMenuItem> items;
    std::vector<itemDef_s *> pointers;
    void copy(const menuDef_t &source)
    {
        menu = source;
        menu.window.dynamicFlags[0] = 0;
        menu.cursorItem[0] = -1;
        menu.slideTimeCounter = menu.fadeTimeCounter = -1;
        items.resize(menu.itemCount);
        pointers.resize(menu.itemCount);
        for (int i = 0; i < menu.itemCount; ++i)
        {
            items[i].copy(*source.items[i], &menu);
            pointers[i] = &items[i].item;
        }
        // Preserve indices referenced by expressions. A stock PC row has
        // two background layers before its action and a text layer after it.
        for (int i = 0; i < menu.itemCount; ++i)
        {
            if (!HostOnlyAction(*source.items[i])) continue;
            for (int j = i > 1 ? i - 2 : 0; j <= i + 1 && j < menu.itemCount; ++j)
            {
                auto &it = items[j].item;
                if (j != i && (!(it.window.staticFlags & 0x100000) || it.type != (j < i ? 0 : 1)))
                    continue;
                it.window.staticFlags |= 0x100000;
                it.window.dynamicFlags[0] = 0;
                it.onEvent = nullptr;
                it.animInfo = nullptr;
            }
        }
        menu.items = pointers.data();
    }
};

struct SeatMenus
{
    uiInfo_s ui{};
    SeatMenu selectors[sizeof(splitSelectors) / sizeof(*splitSelectors)];
    Material *gradient[2]{};
    float heights[2] = {75.f, 75.f};
    float backgroundBlur = 4.8f;
    int catcher = 0, selected = 0;
    unsigned __int64 localBits = 0;

    void init(const UiContext &source)
    {
        auto &dc = ui.uiDC;
        dc.bias = source.bias;
        dc.screenWidth = source.screenWidth;
        dc.screenHeight = source.screenHeight;
        dc.screenAspect = source.screenAspect;
        dc.realTime = cls.realtime;
        dc.cursor.x = 639.0f;
        dc.cursor.y = 479.0f;
        dc.blurMenuStackIndex = -1;
        ui.allowScriptMenuResponse = true;
        // Register strings and keys independently so a focus script cannot
        // release another player's reference on a change of class.
        UILocalVar_Init(&dc.localVars);
        for (const auto &v : source.localVars.table)
        {
            if (!v.name) continue;
            auto *out = reinterpret_cast<UILocalVar *>(UILocalVar_FindOrCreate(&dc.localVars, v.name));
            if (!out) continue;
            if (v.type == UILOCALVAR_STRING) UILocalVar_SetString(out, const_cast<char *>(v.u.string));
            else { out->type = v.type; out->u = v.u; }
        }
        // The stock MP backdrop is a separate, non-interactive menu. Its
        // dimmer and two 75-unit gradients must follow this seat's selector,
        // even after P1 closes their own native menu.
        const auto *background = Menus_FindByName(&source, "pausedbkgnd");
        if (background && background->blurRadius > 0.f) backgroundBlur = background->blurRadius;
        for (int edge = 0; edge != 2; ++edge)
        {
            const auto *item = background && background->items && background->itemCount == 3
                ? background->items[edge + 1] : nullptr;
            if (item)
            {
                gradient[edge] = item->window.background;
                const float height = item->window.rectClient.h;
                if (height > 0.f && height < 240.f) heights[edge] = height;
            }
            if (!gradient[edge])
            {
                auto *name = const_cast<char *>(edge ? "gradient_bottom" : "gradient_top");
                auto *material = DB_FindXAssetHeader(ASSET_TYPE_MATERIAL, name, false, 0).material;
                if (material && !DB_IsXAssetDefault(ASSET_TYPE_MATERIAL, name)) gradient[edge] = material;
            }
        }
        CL_SplitGuestLog(va("Guest pausedbkgnd gradients=%d/%d heights=%.1f/%.1f blur=%.2f",
            int(gradient[0] != nullptr), int(gradient[1] != nullptr), heights[0], heights[1], backgroundBlur));
        for (const char *name : splitSelectors)
        {
            const auto *asset = Menus_FindByName(&source, name);
            if (!asset || !asset->items || asset->itemCount < 1 || asset->itemCount > 2048) continue;
            auto &instance = selectors[dc.menuCount];
            instance.copy(*asset);
            dc.Menus[dc.menuCount++] = &instance.menu;
        }
    }
    ~SeatMenus() { UILocalVar_Shutdown(&ui.uiDC.localVars); }
};

static std::unique_ptr<SeatMenus> s_seatMenus[MAX_LOCAL_CLIENTS];
static thread_local int s_boundSeat = 0;
int N4_MenuOwner() { return s_boundSeat; }
uiInfo_s *CL_SplitGuestContext()
{
    return s_boundSeat ? &s_seatMenus[s_boundSeat]->ui : nullptr;
}
const char *CL_SplitMenuFocus(int slot)
{
    if (unsigned(slot) >= MAX_LOCAL_CLIENTS || (slot && !s_seatMenus[slot])) return "";
    auto *dc = slot ? &s_seatMenus[slot]->ui.uiDC : &uiInfoArray[0].uiDC;
    const auto *menu = Menu_GetFocused(dc);
    return menu && menu->window.name ? menu->window.name : "";
}

// The PC script VM always calls UI_GetInfo(0). Redirect that call only while
// servicing this seat on the game thread, restoring P1 before returning.
extern int bypassKeyClear;
struct SeatMenuScope
{
    SeatMenus &seat;
    const int previous, catcher, flags, clear, selected;
    const unsigned __int64 bits;
    explicit SeatMenuScope(SeatMenus &menus) :
        seat(menus), previous(s_boundSeat), catcher(clientUIActives[0].keyCatchers),
        flags(clientUIActives[0].flags), clear(bypassKeyClear),
        selected(Dvar_GetInt("ui_customclass_selected")), bits(sharedUiInfo.localVisibilityBits[0])
    {
        s_boundSeat = N4_Slot();
        clientUIActives[0].keyCatchers = seat.catcher;
        bypassKeyClear = 0;
        sharedUiInfo.localVisibilityBits[0] = seat.localBits;
        if (selected != seat.selected) Dvar_SetIntByName("ui_customclass_selected", seat.selected);
    }
    ~SeatMenuScope()
    {
        seat.selected = Dvar_GetInt("ui_customclass_selected");
        if (selected != seat.selected) Dvar_SetIntByName("ui_customclass_selected", selected);
        seat.localBits = sharedUiInfo.localVisibilityBits[0];
        sharedUiInfo.localVisibilityBits[0] = bits;
        seat.catcher = clientUIActives[0].keyCatchers;
        clientUIActives[0].keyCatchers = catcher;
        clientUIActives[0].flags = flags;
        bypassKeyClear = clear;
        s_boundSeat = previous;
    }
    SeatMenuScope(const SeatMenuScope &) = delete;
};
