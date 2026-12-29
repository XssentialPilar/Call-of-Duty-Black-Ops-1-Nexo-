#pragma once
// Exact wire release. No negotiation or compatibility alias.
namespace NexoVersion {
inline constexpr unsigned release=0x01040000u;
inline constexpr char text[]="1.4.0";
inline constexpr char scheme[]="nexo-bo1-1.4.0://";
inline constexpr wchar_t wideScheme[]=L"nexo-bo1-1.4.0://";
// Discovery, room control and bridge framing are separate from the engine's
// protocol 1044. Keep earlier clients off the channel even before parsing.
inline constexpr unsigned discoveryPort=47742;
inline constexpr unsigned discoveryGroup=0xefff2a34; // 239.255.42.52
inline constexpr unsigned char beaconFormat=4,roomFormat=3;
inline constexpr char bridgeTag[]="NX4.";
inline constexpr wchar_t deviceKey[]=L"NexoBO1.Invites.1.4.0";
inline constexpr char hello[]="T5P1NXD4";
inline constexpr char exchange[]="T5P1NXJ4";
inline constexpr unsigned char admission[]="NEXO-BO1/1.4.0/admission";
inline constexpr unsigned char caller[]="NEXO-BO1/1.4.0/INV-caller";
inline constexpr unsigned char psk[]="NEXO-BO1/1.4.0/DTLS";
inline constexpr unsigned char kdf[]="NEXO-BO1/1.4.0/DTLS1.2/PSK-AES256-GCM-SHA384";
static_assert(sizeof(hello)==9 && sizeof(exchange)==9 && sizeof(scheme)==sizeof(wideScheme)/sizeof(wchar_t));
}
