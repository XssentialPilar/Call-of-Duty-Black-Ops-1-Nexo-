#pragma once
#include <cstdint>

// Process-local ABI. The launcher supplies this table only after verifying
// the exact private provider it built against. No over-the-wire types, calls
// into game code on worker threads, or STL object ownership across CRTs.
namespace NexoLocale {
constexpr std::uint32_t version=0x01400008u;
using Sink=int (__cdecl *)(void *,const char *key,const char *value);
struct Provider {
    std::uint32_t abi,bytes;
    const char *manifest;
    unsigned (__cdecl *refresh)(int force);
    unsigned (__cdecl *available)();
    unsigned (__cdecl *extensions)();
    const char *(__cdecl *text)(unsigned column,const char *key);
    unsigned (__cdecl *subtitleMask)();
    const char *(__cdecl *subtitle)(unsigned column,const char *key);
    unsigned (__cdecl *readZone)(const char *file,const char *id,
                                 unsigned char *dest,unsigned capacity);
    unsigned (__cdecl *visit)(const char *path,const char *id,unsigned language,
                              unsigned budget,Sink emit,void *context);
    unsigned (__cdecl *inspect)(const char *root,unsigned language,int multiplayer,Sink emit,void *context);
    unsigned (__cdecl *maps)(unsigned localizedMaps,int recheck,int mountedFolder);
    unsigned (__cdecl *voiceMask)(int force);
    // Null path probes the language. A clip returns its positive bank revision or zero.
    int (__cdecl *hasVoice)(unsigned language,const char *path);
    unsigned (__cdecl *streamVoice)(unsigned language,const char *path,unsigned offset,
                                    unsigned char *data,unsigned capacity);
    int (__cdecl *verified)();
    void (__cdecl *shutdown)();
    // One bit per verified LocalLanguage slot for this track (not pack
    // columns). Returns -1 when no Windows preference can be satisfied.
    int (__cdecl *preferred)(unsigned selectable);
};
using Connect=const Provider *(__cdecl *)(std::uint32_t);
inline const Provider *service=nullptr;
inline bool accept(const Provider *api){
    return api && api->abi==version && api->bytes==sizeof(Provider) &&
        api->manifest && api->refresh && api->available && api->extensions && api->text &&
        api->subtitleMask && api->subtitle && api->readZone && api->visit && api->inspect && api->maps && api->voiceMask && api->hasVoice && api->streamVoice && api->verified && api->shutdown && api->preferred;
}
}
