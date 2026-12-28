#pragma once
#include "bo1_card_data.h"
#include "bo1_lan.h"

namespace NexoLan::Cards {
// Local controller/profile index. Guests publish only their primary card.
void publishLocal(int seat,const Wire &card);
void clearLocal(int seat);

// A compact roster row and a native game client index are different keys.
// On a miss the caller must use the default card, never a name match.
bool lookup(int row,Wire &out);
bool lookupGame(int slot,Wire &out);
// Native zero-based ranks. A missing rank must not borrow the primary controller.
void publishRank(int seat,int rank,int prestige);
bool rosterRank(int localSeat,int wireRow,int &rank,int &prestige);
int ownRow(); // Guest only. -1 until the host has identified this channel.

struct Binding {
    Endpoint remote{};
    int local=-1,slot=-1;
};
using Bindings=std::array<Binding,limit(false)>;
// Host only. Constructed in the same loop as the public room roster.
void hostRoster(const RoomInfo &view,const Bindings &bindings);
}
