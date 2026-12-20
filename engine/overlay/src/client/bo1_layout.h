#pragma once
#include "splitscreen.h"
#ifdef BO1_LOCAL_MODULES
#include <ui/bo1_buttons.h>
#include "bo1_screens.h"
#endif
inline bool BO1_Viewport(int w,int h,int slot,int count,LocalClientViewport *out) {
#ifdef BO1_LOCAL_MODULES
    if(PlayerDisplay::bounds(w,h,slot,count,out))return true;
#endif
    return CL_CalculateLocalClientViewport(w,h,slot,count,out);
}
