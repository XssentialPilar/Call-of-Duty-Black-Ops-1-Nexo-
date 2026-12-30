#pragma once
#include <win32/bo1_utf.h>
#include <win32/bo1_accent.h>

// T5 feeds UI_ToUpper both translated UTF-8 strings and original, byte-encoded
// labels. Use the same UTF-8 recognition as R_TextWidth and the draw pass.
// ASCII control bytes, binding commands and icons must survive unchanged.
namespace NexoCase {
inline unsigned upper(unsigned c, bool turkish) {
    if (turkish && c=='i') return 0x130;
    if ((c>='a' && c<='z') || (c>=0xe0 && c<=0xfe && c!=0xf7) ||
        (c>=0x430 && c<=0x44f)) return c-32;
    if (c==0xff) return 0x178;
    if (c==0x131) return 'I';
    if (c==0x17f) return 'S';
    if ((c>=0x101 && c<=0x137 && (c&1)) ||
        (c>=0x13a && c<=0x148 && !(c&1)) ||
        (c>=0x14b && c<=0x177 && (c&1)) ||
        (c>=0x17a && c<=0x17e && !(c&1)) ||
        c==0x491 || c==0x1ebf) return c-1;
    if (c>=0x450 && c<=0x45f) return c-0x50;
    return c;
}

inline unsigned opaque(const unsigned char *p, unsigned room) {
    if (*p=='^' && p[1]) {
        if (p[1]==1 || p[1]==2) return 8; // control, size and packed material
        if ((p[1]>='0' && p[1]<='@') || p[1]=='^' || p[1]=='F' ||
            p[1]=='C' || p[1]=='L' || p[1]=='U') return 2;
    }
    if (*p=='[' && p[1]=='{') {
        for (unsigned k=2;k<room && p[k];++k)
            if (p[k]=='}' && p[k+1]==']') return k+2;
        return room+1; // never submit a partial binding to the engine
    }
    // Characters outside the BMP do not have T5 glyphs. Keep a complete
    // 4-byte sequence opaque rather than uppercasing its continuation bytes.
    if (p[0]>=0xf0 && p[0]<=0xf4 && (p[1]&0xc0)==0x80 &&
        (p[0]!=0xf0 || p[1]>=0x90) && (p[0]!=0xf4 || p[1]<0x90) &&
        (p[2]&0xc0)==0x80 && (p[3]&0xc0)==0x80) return 4;
    return 0;
}

// Reserve one byte for NUL *before* emitting a complete character.
// va("%s") uses a 1024-byte ring slot, even when its input is longer.
template<unsigned N, class Legacy, class Pair>
inline unsigned title(char (&dst)[N], const char *source, bool turkish,
                      Legacy legacyUpper, Pair dbcsPair) {
    static_assert(N>0 && N<=1024);
    const auto *p=reinterpret_cast<const unsigned char*>(source);
    unsigned n=0;
    while (n<N-1 && p && *p) {
        unsigned bytes=opaque(p,N-1-n);
        int used=1;
        unsigned cp=0;
        if (!bytes) {
            if (*p<128) {
                cp=*p;
                if (p[1]==0xcc) {
                    if (const auto composed=NexoUtf::latinAccent(*p,p[2])) {
                        cp=composed;
                        used=3;
                    }
                }
            } else {
                cp=NexoUtf::decode(p[0],p[1],p[0]>=0xe0 && p[1]?p[2]:0,used);
                if (!cp && p[1] && dbcsPair(p[0],p[1])) bytes=2;
            }
        }
        if (bytes) {
            if (bytes>=N-n) break;
            unsigned i=0;
            while (i<bytes && p[i]) ++i;
            if (i!=bytes) break;
            for (unsigned j=0;j<bytes;++j) dst[n++]=char(*p++);
        } else if (!cp) {
            dst[n++]=char(legacyUpper(*p++));
        } else {
            char enc[3]={'S','S',0}; // German sharp s expands to SS
            int size;
            if (cp==0xdf) size=2;
            else if (cp==0x149) {
                // Deprecated LATIN SMALL LETTER N PRECEDED BY APOSTROPHE.
                size=NexoUtf::encode(0x2bc,enc);
                enc[size++]='N';
            } else size=NexoUtf::encode(upper(cp,turkish),enc);
            if (unsigned(size)>=N-n) break;
            for (int i=0;i<size;++i) dst[n++]=enc[i];
            p+=used;
        }
    }
    dst[n]='\0';
    return n;
}
}
