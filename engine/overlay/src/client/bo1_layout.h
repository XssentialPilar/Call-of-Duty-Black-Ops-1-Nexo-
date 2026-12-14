#pragma once
#include "splitscreen.h"
#ifdef BO1_LOCAL_MODULES
#include <ui/bo1_buttons.h>
#endif
inline bool BO1_Viewport(int w,int h,int slot,int count,LocalClientViewport *out) {
    // Player one always owns the full top row in a two-player match.
    return CL_CalculateLocalClientViewport(w,h,slot,count,out);
}
