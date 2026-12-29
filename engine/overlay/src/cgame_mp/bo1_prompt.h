#pragma once

// Use the individual camera's safe span in the same units as UI_TextWidth.
// Reserve the icon and both outer margins before measuring a localized hint.
// A single typographic scale keeps button, noun, price and suffix on one line.
namespace LocalPrompt {
inline float available(float width, float icon, float offset)
{
    if (!(width > 0.f)) width = 640.f;
    const float reserve = (icon>0.f?icon:0.f) + 2.f*(offset>0.f?offset:-offset);
    const float budget = width*.82f - reserve - 4.f;
    return budget>1.f?budget:1.f;
}
inline float fit(float scale, float width, float unit)
{
    return unit>0.f && scale*unit>width ? width/unit : scale;
}
}
