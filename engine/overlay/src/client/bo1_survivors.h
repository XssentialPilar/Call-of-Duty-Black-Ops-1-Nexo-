#pragma once
// Written by the Solo lobby only. The server consumes the immutable match copy.
// A different level, frontend visit, remote game or campaign disarms it.
namespace Survivors {
inline int count=0,skill=1;
inline char levelName[64]{};
inline const char *difficulty(int i) {
    constexpr const char *modes[]={"easy","normal","hard","fu"};
    return modes[unsigned(i)<4?i:1];
}
inline void reset(){count=0;levelName[0]=0;}
}
