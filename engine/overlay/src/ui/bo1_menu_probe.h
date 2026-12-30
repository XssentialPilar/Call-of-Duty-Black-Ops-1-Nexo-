#pragma once
// Opt-in background regression. The normal host must never write its
// localization.txt or paint a page in response to a QA environment variable.
namespace NexoMenuProbe {
inline constexpr int locales[]={19,1,3,5,8,9,10,11,14,15,16,17,18};
inline constexpr const char *pages[]={
    "blackout_3d_tv","briefing","credits","default_menu","dummy_menu",
    "first_time_blackout_3d_tv","first_time_safe_area_adjust","fullscreen_error",
    "levels_unlock","lobby_leaderboard","main","main_setup","match_performance_gametypes_list",
    "match_performance_histogram","menu_fileshare_aar_loading","menu_fileshare_aar_wager_loading",
    "menu_game_mode_upload_confirm","menu_screenshot","menu_toast_popup","openblops_bot_settings",
    "overheadmap","pausedbkgnd","popup_connectingtodwhandler","popup_gettinglb",
    "recent_performance_histogram","server_browser_main","systemlink_warning","systemlink_warning_coop",
    "uiblur","zombietron_pausedbkgnd"
};
inline const void *owner=nullptr;
inline bool active=false, complete=false, painting=false;
inline int locale=-1, index=0, frames=0, texts=0, original=-1;
inline int subtitle=-1;
inline bool safeArea(){
    return active && index>=0 && index<30 && !std::strcmp(pages[index],"first_time_safe_area_adjust");
}
inline char photo[13][30][64]{};
}
