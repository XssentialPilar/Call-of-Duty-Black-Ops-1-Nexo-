#pragma once
#include <win32/bo1_languages.h>
// UI thread only. Switch the track and refresh cached menu captions together.
bool BO1_ChooseMenuLanguage(LocalLanguage::Kind kind, int index);
