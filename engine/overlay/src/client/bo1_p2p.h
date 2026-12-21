#pragma once
#include "bo1_lan_protocol.h"

namespace NexoLan::Ice {
// Virtual addresses never enter Winsock. Only deliver datagrams from the ICE
// receive queue with these IDs. LAN scope and parsed IP addresses stay local.
constexpr Endpoint host{0xc0000201u,3074};
constexpr unsigned maxCode=1024;
// A shared lobby is already listening when the host copies its link.
// A two-way pass still needs time for both players to finish the exchange.
constexpr unsigned roomCheckMs=30000;
constexpr unsigned roomRetryWindowMs=90000;
// Worker-side upper bound. The UI stops the session at the shared deadline.
constexpr unsigned roomJoinMaxMs=roomCheckMs+roomRetryWindowMs;
// A single clock across ICE, verification and the first roster. Rebuilding
// a retired ICE agent must not give the player another full attempt.
// Menu time is excluded only when the network is waiting for user input.
struct JoinClock {
    unsigned origin=0,started=0,pausedAt=0,pausedMs=0;
    bool paused=false,retrying=false;
    void start(unsigned now){*this={};origin=started=now;}
    void waitForInput(unsigned now){
        if(!paused){pausedAt=now;paused=true;}
    }
    void resume(unsigned now){
        if(paused){pausedMs+=now-pausedAt;paused=false;}
    }
    unsigned elapsed(unsigned now)const{return (paused?pausedAt:now)-started-pausedMs;}
    unsigned budget()const{return retrying?roomRetryWindowMs:roomCheckMs;}
    unsigned remaining(unsigned now)const{
        const auto ms=elapsed(now);
        return ms<budget()?budget()-ms:0;
    }
    bool retry(unsigned now){
        if(retrying || remaining(now))return false;
        started=now;pausedMs=0;paused=false;retrying=true;
        return true;
    }
};
unsigned checkRemainingMs();
enum class Phase { Idle, Gathering, Code, Checking, Connected, Failed, Pass, Receipt, Blocked };
// Shared lobby invitations. Service and menu operations run on the main thread.
bool createRoom(bool stun);
bool sharedHost();
bool sharedGuest();
void service(int capacity);
void retire(Endpoint peer);
void clearParty();
void includePlayer(Endpoint peer);
bool inParty(uint32_t ip);
bool roomUnavailable();
bool renewRoom();
bool setUnlimited(bool enabled);
bool unlimited();
unsigned remaining();
const char *roomCode();
bool joinRoom(const char *link,bool stun);
bool retryRoomRoute(unsigned remainingMs);
bool pasteRoom(bool stun);
bool copyRoom();
bool begin(bool asHost,bool stun,const char *offer=nullptr);
Phase phase();
// Main-thread only. The view is valid only during the current exchange stage.
const char *visibleCode();
bool exportCode(char (&out)[maxCode]);
bool importCode(bool asHost,bool stun,const char *text);
bool connect(const char *answer=nullptr);
unsigned seconds();
unsigned attempt();
void receiptSent();
bool keep();
bool copy();
bool paste(bool asHost,bool stun);
bool active();
bool live(uint32_t ip);
int count();
void cancel();
void reset();
void established(Endpoint remote);
bool bindKey(Endpoint remote,unsigned char *key,size_t length);
bool send(Endpoint remote,const unsigned char *data,size_t length);
int receive(Endpoint &from,unsigned char *buffer,int capacity);
}
