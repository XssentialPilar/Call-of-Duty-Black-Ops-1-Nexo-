#pragma once
#include <array>
#include <cstdint>
#include <cstring>

// Portable card. Never copy engine structs, user IDs or profile paths onto the wire.
// Header: version, clan style, signed background ID, four clan bytes, reserved.
// Layer: icon, color, x/y, x/y scale, angle, outline, flip, reserved.
namespace NexoLan::Cards {
using Wire = std::array<unsigned char, 16 + 12 * 28>;
inline unsigned read16(const Wire &w, int i) {
    return unsigned(w[i]) | (unsigned(w[i+1]) << 8);
}
inline int readId(const Wire &w, int i) {
    const unsigned id = read16(w,i);
    return id == 65535u ? -1 : int(id);
}
inline void write16(Wire &w, int i, unsigned value) {
    w[i] = static_cast<unsigned char>(value);
    w[i+1] = static_cast<unsigned char>(value >> 8);
}
inline std::uint32_t bits(const Wire &w, int i) {
    return read16(w,i) | (read16(w,i+2) << 16);
}
inline void putFloat(Wire &w, int i, float value) {
    std::uint32_t u;
    static_assert(sizeof u == sizeof value);
    std::memcpy(&u,&value,sizeof u);
    write16(w,i,u); write16(w,i+2,u >> 16);
}
inline float getFloat(const Wire &w, int i) {
    const auto u=bits(w,i);
    float value;
    std::memcpy(&value,&u,sizeof u);
    return value;
}
inline bool tagChar(unsigned c) {
    return c>=32 && c<=126 && c!='^' && c!='\\' && c!='"' && c!=';';
}
inline bool valid(const Wire &w) {
    if (w[0]!=1 || w[1]>15 || readId(w,2)>4095) return false;
    bool end=false;
    for(int i=4;i<8;++i) {
        if(!w[i]) end=true;
        else if(end || !tagChar(w[i])) return false;
    }
    for(int i=8;i<16;++i) if(w[i]) return false;
    for(int i=16;i<int(w.size());i+=28) {
        if(readId(w,i)>4095 || read16(w,i+2)>2047 ||
           w[i+24]>1 || w[i+25]>1 || w[i+26] || w[i+27]) return false;
        // Compare IEEE magnitudes before creating floats, even under /fp:fast.
        for(int k=4;k<=20;k+=4) {
            const auto u=bits(w,i+k);
            const unsigned limit=k<=8?0x3f800000u:k<=16?0x40800000u:0x43b40000u;
            if((u&0x7fffffffu)>limit || (k==20 && u>0x80000000u)) return false;
        }
    }
    return true;
}
}
