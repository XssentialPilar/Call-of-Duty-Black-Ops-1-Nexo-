#pragma once

// Shared split-screen typography in the game's 480-line coordinate system.
// Each mode supplies its own frame origin, menu groups, materials and tint.
namespace LobbyMetrics {
    constexpr float rowHeight=16.f, listWidth=234.5f, rightInset=16.f;
    constexpr float mpListWidth=listWidth+1.f;
    constexpr float nameInset=34.5f, nameWidth=listWidth-nameInset-3.f;
    constexpr float nameScale=.265f, nameBaseline=7.35f;
    constexpr float badgeOffset=26.625f, badgeSize=15.f;
    constexpr float actionHeight=17.f, actionStep=19.f;
    constexpr float actionInset=17.3f, actionBaseline=16.75f, actionScale=.319f;
    constexpr float promptInset=.75f, promptBaseline=15.6f, promptScale=.30f;
    static_assert(badgeSize<rowHeight && actionHeight<actionStep);
    constexpr float listX(float right,float width=listWidth) { return right-rightInset-width; }
    constexpr float rowY(float top,int slot) { return top+slot*rowHeight; }
    constexpr float nameY(float center,float scale,bool plainText=false) {
        // MP has plain text, while ZM reserves space for an inline join icon.
        return center+(plainText?nameBaseline-1.5f:nameBaseline)*(scale/nameScale);
    }
}
