// Observe existing panel state, without invoking painting code or polling
// network phases. A new connection status, hover, tab or key is not a popup.
static NexoMenuCues::Panel foregroundPanel(int slot) {
    using Panel=NexoMenuCues::Panel;
    using Page=Party::Page;
    const auto &picker=MonitorMenu::state[slot];
    if(picker.open && paused(slot))return picker.audio?Panel::Audio:Panel::Display;
    if(slot)return Panel::None;
    if(Party::editing())
        return Party::Osk::edit.list==Party::Osk::List::None?Panel::Keyboard:Panel::KeyList;
    switch(Party::page){
        case Page::Local:return Panel::Local;
        case Page::Home:return Panel::Lan;
        case Page::Find:return Panel::Search;
        case Page::Inspect:return Panel::Inspect;
        case Page::Ready:return Panel::Guest;
        case Page::Settings:return Panel::Settings;
        case Page::Link:return Panel::Link;
        default:break;
    }
    if(PlayerPage::active() || PlayerPage::asking())return Panel::Player;
    if(Online::entry)return Panel::Access;
    if(Online::active())return Online::Pair::open?Panel::PrivateMatch:Panel::Browser;
    if(guideOpen)return Panel::Guide;
#ifdef KISAK_MP
    // Retain the parent while the native map, class or bot picker covers it.
    if(Party::returnToGuest && Party::child>=0)return Panel::Guest;
    if(room.active && splitLobby && splitLobby->editing)return Panel::Rules;
#else
    if(room.active && solo && options)return Panel::Rules;
#endif
    return Panel::None;
}

static void updateMenuSounds(bool ready) {
    using namespace NexoMenuCues;
    const bool active=ready && BO1_Local() && !BO1_Standby();
    for(int seat=0;seat<4;++seat){
        Track &track=NexoMenuCues::seats[seat];
        if(!active){track={};continue;}
        const auto panel=foregroundPanel(seat);
        const auto cue=track.advance(panel);
        if(cue==Cue::None)continue;
        const char *name=alias(cue);
        // The bank belongs to this mode. Do not cache pointers across a
        // handoff, create a substitute voice, or change Windows volume.
        const bool present=SND_FindAlias(name)!=nullptr;
        if(present){
            UI_PlaySound(char(seat),const_cast<char*>(name));
            track.native=false; // The observation above was our own request.
        }
        if(N4_BackgroundTest())
            BO1_Trace(va("QA panel cue J%d panel=%d %s available=%d",seat+1,int(panel),name,int(present)));
    }
}
