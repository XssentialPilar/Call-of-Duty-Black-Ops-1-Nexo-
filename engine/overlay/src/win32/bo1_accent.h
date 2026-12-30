#pragma once
namespace NexoUtf {
// Second byte of a combining accent after 0xCC. Fold only supported
// Latin base/mark pairs so T5 measures one glyph for pasted NFD text.
inline unsigned latinAccent(unsigned base,unsigned trail) {
    switch (trail) {
    case 0x80: // COMBINING GRAVE ACCENT
        switch (base) {
        case 'A': return 0x00c0;
        case 'E': return 0x00c8;
        case 'I': return 0x00cc;
        case 'O': return 0x00d2;
        case 'U': return 0x00d9;
        case 'a': return 0x00e0;
        case 'e': return 0x00e8;
        case 'i': return 0x00ec;
        case 'o': return 0x00f2;
        case 'u': return 0x00f9;
        default: return 0;
        }
    case 0x81: // COMBINING ACUTE ACCENT
        switch (base) {
        case 'A': return 0x00c1;
        case 'C': return 0x0106;
        case 'E': return 0x00c9;
        case 'I': return 0x00cd;
        case 'L': return 0x0139;
        case 'N': return 0x0143;
        case 'O': return 0x00d3;
        case 'R': return 0x0154;
        case 'S': return 0x015a;
        case 'U': return 0x00da;
        case 'Y': return 0x00dd;
        case 'Z': return 0x0179;
        case 'a': return 0x00e1;
        case 'c': return 0x0107;
        case 'e': return 0x00e9;
        case 'i': return 0x00ed;
        case 'l': return 0x013a;
        case 'n': return 0x0144;
        case 'o': return 0x00f3;
        case 'r': return 0x0155;
        case 's': return 0x015b;
        case 'u': return 0x00fa;
        case 'y': return 0x00fd;
        case 'z': return 0x017a;
        default: return 0;
        }
    case 0x82: // COMBINING CIRCUMFLEX ACCENT
        switch (base) {
        case 'A': return 0x00c2;
        case 'C': return 0x0108;
        case 'E': return 0x00ca;
        case 'G': return 0x011c;
        case 'H': return 0x0124;
        case 'I': return 0x00ce;
        case 'J': return 0x0134;
        case 'O': return 0x00d4;
        case 'S': return 0x015c;
        case 'U': return 0x00db;
        case 'W': return 0x0174;
        case 'Y': return 0x0176;
        case 'a': return 0x00e2;
        case 'c': return 0x0109;
        case 'e': return 0x00ea;
        case 'g': return 0x011d;
        case 'h': return 0x0125;
        case 'i': return 0x00ee;
        case 'j': return 0x0135;
        case 'o': return 0x00f4;
        case 's': return 0x015d;
        case 'u': return 0x00fb;
        case 'w': return 0x0175;
        case 'y': return 0x0177;
        default: return 0;
        }
    case 0x83: // COMBINING TILDE
        switch (base) {
        case 'A': return 0x00c3;
        case 'I': return 0x0128;
        case 'N': return 0x00d1;
        case 'O': return 0x00d5;
        case 'U': return 0x0168;
        case 'a': return 0x00e3;
        case 'i': return 0x0129;
        case 'n': return 0x00f1;
        case 'o': return 0x00f5;
        case 'u': return 0x0169;
        default: return 0;
        }
    case 0x84: // COMBINING MACRON
        switch (base) {
        case 'A': return 0x0100;
        case 'E': return 0x0112;
        case 'I': return 0x012a;
        case 'O': return 0x014c;
        case 'U': return 0x016a;
        case 'a': return 0x0101;
        case 'e': return 0x0113;
        case 'i': return 0x012b;
        case 'o': return 0x014d;
        case 'u': return 0x016b;
        default: return 0;
        }
    case 0x86: // COMBINING BREVE
        switch (base) {
        case 'A': return 0x0102;
        case 'E': return 0x0114;
        case 'G': return 0x011e;
        case 'I': return 0x012c;
        case 'O': return 0x014e;
        case 'U': return 0x016c;
        case 'a': return 0x0103;
        case 'e': return 0x0115;
        case 'g': return 0x011f;
        case 'i': return 0x012d;
        case 'o': return 0x014f;
        case 'u': return 0x016d;
        default: return 0;
        }
    case 0x87: // COMBINING DOT ABOVE
        switch (base) {
        case 'C': return 0x010a;
        case 'E': return 0x0116;
        case 'G': return 0x0120;
        case 'I': return 0x0130;
        case 'Z': return 0x017b;
        case 'c': return 0x010b;
        case 'e': return 0x0117;
        case 'g': return 0x0121;
        case 'z': return 0x017c;
        default: return 0;
        }
    case 0x88: // COMBINING DIAERESIS
        switch (base) {
        case 'A': return 0x00c4;
        case 'E': return 0x00cb;
        case 'I': return 0x00cf;
        case 'O': return 0x00d6;
        case 'U': return 0x00dc;
        case 'Y': return 0x0178;
        case 'a': return 0x00e4;
        case 'e': return 0x00eb;
        case 'i': return 0x00ef;
        case 'o': return 0x00f6;
        case 'u': return 0x00fc;
        case 'y': return 0x00ff;
        default: return 0;
        }
    case 0x8a: // COMBINING RING ABOVE
        switch (base) {
        case 'A': return 0x00c5;
        case 'U': return 0x016e;
        case 'a': return 0x00e5;
        case 'u': return 0x016f;
        default: return 0;
        }
    case 0x8b: // COMBINING DOUBLE ACUTE ACCENT
        switch (base) {
        case 'O': return 0x0150;
        case 'U': return 0x0170;
        case 'o': return 0x0151;
        case 'u': return 0x0171;
        default: return 0;
        }
    case 0x8c: // COMBINING CARON
        switch (base) {
        case 'C': return 0x010c;
        case 'D': return 0x010e;
        case 'E': return 0x011a;
        case 'L': return 0x013d;
        case 'N': return 0x0147;
        case 'R': return 0x0158;
        case 'S': return 0x0160;
        case 'T': return 0x0164;
        case 'Z': return 0x017d;
        case 'c': return 0x010d;
        case 'd': return 0x010f;
        case 'e': return 0x011b;
        case 'l': return 0x013e;
        case 'n': return 0x0148;
        case 'r': return 0x0159;
        case 's': return 0x0161;
        case 't': return 0x0165;
        case 'z': return 0x017e;
        default: return 0;
        }
    case 0xa7: // COMBINING CEDILLA
        switch (base) {
        case 'C': return 0x00c7;
        case 'G': return 0x0122;
        case 'K': return 0x0136;
        case 'L': return 0x013b;
        case 'N': return 0x0145;
        case 'R': return 0x0156;
        case 'S': return 0x015e;
        case 'T': return 0x0162;
        case 'c': return 0x00e7;
        case 'g': return 0x0123;
        case 'k': return 0x0137;
        case 'l': return 0x013c;
        case 'n': return 0x0146;
        case 'r': return 0x0157;
        case 's': return 0x015f;
        case 't': return 0x0163;
        default: return 0;
        }
    case 0xa8: // COMBINING OGONEK
        switch (base) {
        case 'A': return 0x0104;
        case 'E': return 0x0118;
        case 'I': return 0x012e;
        case 'U': return 0x0172;
        case 'a': return 0x0105;
        case 'e': return 0x0119;
        case 'i': return 0x012f;
        case 'u': return 0x0173;
        default: return 0;
        }
    default: return 0;
    }
}
}
