#pragma once
namespace NexoMix {
inline constexpr const char *preset(int setup,int level) noexcept {
    constexpr const char *names[3][2]={{"tv_quiet","tv_loud"},{"surround_quiet","surround_loud"},
        {"headphone_quiet","headphone_loud"}};
    return names[unsigned(setup)<3?setup:0][level==1?1:0];
}
}
