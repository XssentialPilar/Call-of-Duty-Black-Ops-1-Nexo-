#pragma once

// The input handlers may accept a mouse click, a key and a pad event during
// one update. Cue only the visible panel change, never the raw input.
namespace NexoMenuCues {
enum class Panel {
    None, Local, Lan, Search, Inspect, Guest, Settings, Link,
    Access, Browser, PrivateMatch, Keyboard, KeyList, Guide, Audio, Display, Rules, Player
};
enum class Cue { None, Open, Close };

constexpr const char *alias(Cue cue) {
    return cue==Cue::Open ? "uin_navigation_menu_lg_open" :
           cue==Cue::Close ? "uin_navigation_menu_lg_close" : nullptr;
}

constexpr int depth(Panel panel) {
    switch(panel) {
    case Panel::None:return 0;
    case Panel::Lan:case Panel::Browser:return 2;
    case Panel::Search:case Panel::Guest:return 3;
    case Panel::Inspect:case Panel::Settings:case Panel::Link:return 4;
    case Panel::Keyboard:return 5;
    case Panel::KeyList:return 6;
    default:return 1;
    }
}

struct Track {
    Panel shown=Panel::None;
    bool native=false;
    Cue advance(Panel next) {
        const Panel old=shown;
        shown=next;
        const bool covered=native;
        native=false;
        if(old==next || covered)return Cue::None;
        return depth(next)<depth(old)?Cue::Close:Cue::Open;
    }
};

// Only the main UI thread produces these transitions. A stock onOpen or
// onClose script takes precedence over our overlay during that same update.
inline Track seats[4];
}
