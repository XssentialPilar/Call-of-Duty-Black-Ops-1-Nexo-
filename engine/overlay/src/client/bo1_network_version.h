#pragma once
// Exact wire release. No negotiation or compatibility alias.
namespace NexoVersion {
// Keep the low two bits clear for the Story and Multiplayer ABI tags.
inline constexpr unsigned release=0x01040208u;
static_assert((release & 3u) == 0);
inline constexpr char text[]="1.4.2-s2";
inline constexpr char scheme[]="nexo-bo1-1.4.2-s2://";
inline constexpr wchar_t wideScheme[]=L"nexo-bo1-1.4.2-s2://";
// Discovery, room control and bridge framing are separate from the engine's
// protocol 1044. Keep earlier clients off the channel even before parsing.
inline constexpr unsigned discoveryPort=47745;
inline constexpr unsigned discoveryGroup=0xefff2a37; // 239.255.42.55
inline constexpr unsigned char beaconFormat=4,roomFormat=3;
inline constexpr char bridgeTag[]="NX6.";
inline constexpr wchar_t deviceKey[]=L"NexoBO1.Invites.1.4.2-s2";
inline constexpr char hello[]="T5P1NXD6";
inline constexpr char exchange[]="T5P1NXJ6";
inline constexpr unsigned char admission[]="NEXO-BO1/1.4.2-s2/admission";
inline constexpr unsigned char caller[]="NEXO-BO1/1.4.2-s2/INV-caller";
inline constexpr unsigned char psk[]="NEXO-BO1/1.4.2-s2/DTLS";
inline constexpr unsigned char kdf[]="NEXO-BO1/1.4.2-s2/DTLS1.3/X25519-PSK-CHACHA20-POLY1305-SHA256-CID";
static_assert(sizeof(hello)==9 && sizeof(exchange)==9 && sizeof(scheme)==sizeof(wideScheme)/sizeof(wchar_t));
}
