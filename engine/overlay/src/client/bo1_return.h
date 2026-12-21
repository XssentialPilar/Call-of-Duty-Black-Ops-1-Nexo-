#pragma once
#include "bo1_lan.h"
#include <atomic>

namespace NexoLan::Lobby {
// A map ends before the party. Retain only the established DTLS channels.
// Never accept game traffic or a fresh handshake in the frontend.
enum class Side { None, Host, Guest };
inline std::atomic<Side> side{Side::None};
inline bool waiting(){return side.load()!=Side::None;}
inline bool host(){return side.load()==Side::Host;}
inline bool guest(){return side.load()==Side::Guest;}
// The fields below are main-thread only. UI state contains no credentials.
inline bool restore=false,locked=false;
inline Endpoint peer{};
inline int seat=-1;
inline char nick[maxName+1]{};
inline RoomInfo last{};
struct Visitor { Endpoint endpoint; RoomPlayer player; unsigned seen;bool present; };
inline Visitor visitors[seats]{};
inline void remember(int slot,Endpoint endpoint,const RoomPlayer &player){
    if(unsigned(slot)>=seats || !endpoint.port)return;
    // Keep one possible return per native seat. A reconnect can move a peer
    // to a different seat, and repeated joins must not exhaust this table.
    for(auto &v:visitors)if(v.endpoint==endpoint)v={};
    visitors[slot]={endpoint,player,0,false};
    visitors[slot].player.loading=false;
}
inline void heard(Endpoint endpoint,unsigned now){
    // During gameplay, an authenticated query only inspects the roster.
    // A retained guest confirms presence again after the host returns.
    if(!host() || !endpoint.port)return;
    for(auto &v:visitors)if(v.endpoint==endpoint){
        v.seen=now;v.present=true;return;
    }
}
inline void reset(){
    side.store(Side::None);
    restore=locked=false;peer={};seat=-1;nick[0]=0;last={};
    for(auto &v:visitors)v={};
}
void leave();
}
