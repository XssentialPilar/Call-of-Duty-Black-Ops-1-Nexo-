#pragma once
#include <algorithm>

// All limits refer to incremental texture demand, never an allocation.
// Keep the signed stream allocator below INT_MAX even on large x64 hosts.
namespace bo1memory {
using Bytes=unsigned long long;
constexpr Bytes MiB=1048576, ceiling=1024*MiB;
inline Bytes hostRoom(Bytes va, Bytes ram, Bytes commit, bool measured){
    const Bytes legacy=(std::min)(va/3,ram/4);
    if(!measured)return legacy;
    // Headroom for the next map, render targets, audio and fragmentation.
    // Ten 8 MiB reads and new models also need room during an upload.
    const Bytes open=va>1280*MiB?va-1280*MiB:0;
    const Bytes extra=(std::min)(open,va/2);
    return (std::min)((std::min)((std::max)(legacy,extra),ram/4),commit/3);
}
inline unsigned initialRoom(Bytes stream,Bytes va,Bytes ram,Bytes commit){
    if(va<512*MiB || ram<768*MiB || commit<384*MiB)return 0;
    const Bytes headroom=(std::min)(stream/2,128*MiB);
    const Bytes room=(std::min)(stream-headroom,hostRoom(va,ram,commit,true));
    const Bytes safe=(std::min)((std::min)(va/6,ram/8),commit/6);
    // Keep the conservative fraction on small machines. The additional
    // cache tier may consume only space above the OS/process reserves.
    const Bytes extra=(std::min)(va>1280*MiB?va-1280*MiB:0,
                                 (std::min)(ram/4,commit/4));
    return unsigned((std::min)(ceiling,(std::min)(room,(std::max)(safe,extra))));
}
}
