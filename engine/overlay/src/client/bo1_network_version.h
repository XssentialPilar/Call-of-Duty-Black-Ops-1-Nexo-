#pragma once
// Exact wire release. No negotiation or compatibility alias.
namespace NexoVersion {
inline constexpr unsigned release=0x01030C00u;
inline constexpr char text[]="1.3.12";
inline constexpr char scheme[]="nexo-bo1-1.3.12://";
inline constexpr wchar_t wideScheme[]=L"nexo-bo1-1.3.12://";
inline constexpr char hello[]="T5P1NXD3";
inline constexpr char exchange[]="T5P1NXJ3";
inline constexpr unsigned char psk[]="NEXO-BO1/1.3.12/DTLS";
inline constexpr unsigned char kdf[]="NEXO-BO1/1.3.12/DTLS1.2/PSK-AES256-GCM-SHA384";
static_assert(sizeof(hello)==9 && sizeof(exchange)==9 && sizeof(scheme)==sizeof(wideScheme)/sizeof(wchar_t));
}
