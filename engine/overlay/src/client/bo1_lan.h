#pragma once
#include "bo1_lan_protocol.h"
namespace NexoLan {
#ifdef KISAK_SP
inline constexpr bool zombies=true;
#else
inline constexpr bool zombies=false;
#endif
inline constexpr int seats=limit(zombies);
bool kickOnline(Endpoint peer,uint64_t instance);
bool modal();
bool panel();
const char *alias(int slot);
void clearNames();
void stage(const LocalNames &players);
bool commandDue(uint32_t now);
int reserveGameBuffer();
void refresh();
void closeList();
const List &servers();
// Poll from the active browser or its child screens on the UI thread.
// One pinned endpoint at a time. A timeout cancels the LAN join.
bool requestRoom(Endpoint peer);
const RoomInfo *roomInfo(Endpoint peer);
bool roomPending(Endpoint peer);
bool roomClosed(Endpoint peer);
void cancelRoom();
bool roomPacket(const unsigned char *ip,unsigned port,const unsigned char *data,int size);
bool roomWorkPending();
const char *status();
bool nearby(uint32_t address);
bool hosting();
bool allow(const unsigned char *ip);
bool prepare();
void setListed(bool enabled);
void setJoinInProgress(bool enabled);
void markInProgress();
bool inProgress();
bool accepting();
bool acceptsPlayer(const unsigned char *ip);
void activate();
void expect(int players);
int expected();
int originalCapacity();
// Only gameTransportOwned is queried from the socket thread. The remaining
// lifecycle hooks run on the main thread, outside the transport lock.
bool gameTransportOwned();
bool takeGameJoin(const char *address,const char *ticket);
bool guestDestination(const char *address);
bool retainOnHostDisconnect();
bool pollHostReturn(Endpoint peer);
void serverChannelsClosed();
void finish();
void stop();
void publish(const Server *s,const RoomInfo *room=nullptr);
void address(char (&out)[32],unsigned port);
void frame();
void start(const char *map,int localSeats);
void join(Endpoint peer,const char *map,const char *name);
}
