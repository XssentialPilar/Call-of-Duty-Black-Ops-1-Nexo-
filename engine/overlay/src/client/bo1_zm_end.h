#pragma once
#include <atomic>
#include <cstring>
namespace bo1zm {
// The last player can stay in PM_NORMAL with one health point throughout
// the game-over message. Only a server-level notification ends this match.
struct Match {
    std::atomic<bool> ended{false};
    void notice(const char *name) {
        if(name && std::strcmp(name,"end_game")==0) ended.store(true,std::memory_order_relaxed);
    }
    void reset(){ended.store(false,std::memory_order_relaxed);}
    bool active() const {return ended.load(std::memory_order_relaxed);}
};
inline Match match;
inline bool gameOver(bool ending,int mode) {return ending && mode!=5;}
}
#if defined(KISAK_SP) && defined(BO1_LOCAL_MODULES)
#include <client/splitscreen.h>
namespace bo1zm {
inline bool shared(){
    return match.active() && CL_SplitScreenSessionRequested() && N4_Count()>1;
}
}
#endif
