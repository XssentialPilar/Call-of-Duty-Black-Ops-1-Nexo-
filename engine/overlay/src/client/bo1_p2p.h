#pragma once
#include "bo1_lan_protocol.h"

namespace NexoLan { class Dtls; }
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
// RouterOnly permits requests solely to the on-link gateway. Internet
// allows an automatic bridge only when both PCs use that policy.
enum class AddressMode { Local, RouterOnly, Internet };
enum class BridgeState { Off, Connecting, Unavailable, Listening, Relayed };
BridgeState bridgeState();
// Local privacy preference for future rooms. An active invitation pins its
// route on both PCs until disconnect. A private guest inherits the host policy.
void setBridgeOnly(bool enabled);
bool bridgeOnly();
// Lobby thread. A locked room keeps only established associations.
bool roomLocked();
void lockRoom();
bool unlockRoom();
bool revoke(Endpoint peer,uint64_t instance);
unsigned admissionCapacity();
unsigned relayCount();
struct Routes {
    unsigned direct=0,turn=0,web=0,checking=0;
    bool configured=false;
};
Routes routesInUse();
bool createRoom(AddressMode mode);
inline bool createRoom(bool internet){return createRoom(internet?AddressMode::Internet:AddressMode::Local);}
bool publicRoute();
// Inverse connection setup only. The original host still runs the match.
bool createGuestLink(AddressMode mode);
bool reversePending(AddressMode mode);
inline bool createGuestLink(bool internet){return createGuestLink(internet?AddressMode::Internet:AddressMode::Local);}
inline bool reversePending(bool internet){return reversePending(internet?AddressMode::Internet:AddressMode::Local);}
bool waitingForHost();
bool pollGuestLink();
bool contactGuest(const char *link,int capacity);
bool pasteGuestLink(int capacity);
enum class LinkIssue { None, Clipboard, Version, Invalid, Multiple, WrongMode, NeedRoom, NeedGuest, Busy, Capacity, Duplicate, Transport, Privacy, BridgeUnavailable };
LinkIssue linkIssue();
const char *linkMessage(bool spanish);
#ifdef NEXO_TEST_KEY
bool testOtherRecipient(const char *text,char (&out)[maxCode]);
bool testClipboard(const wchar_t *text,size_t length,char (&code)[maxCode]);
#endif
enum class Contact { Idle, Checking, Verifying, Failed, Previous };
Contact guestContact();
Contact inboundContact();
bool sharedHost();
bool sharedGuest();
void service(int capacity);
void retire(Endpoint peer,uint64_t instance);
void clearParty();
void includePlayer(Endpoint peer);
bool inParty(uint32_t ip);
bool roomUnavailable();
enum class PortState { Direct, Checking, Temporary, Unconfirmed, LocalOnly, Changed };
PortState roomPort();
bool refreshRoomRoute();
bool renewRoom();
bool setUnlimited(bool enabled);
bool unlimited();
unsigned remaining();
const char *roomCode();
bool joinRoom(const char *link,bool stun);
// Menu thread, shared guest only. A returned challenge is contact evidence,
// never confirmation of a seat, session, or password.
bool hostChallengeReceived();
bool retryRoomRoute(unsigned remainingMs);
bool pasteRoom(bool stun);
bool copyRoom(unsigned expectedSequence=0);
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
// Nonzero while a particular virtual transport owns the slot.
uint64_t generation(Endpoint remote);
bool established(Endpoint remote,uint64_t instance);
// Called with the session lock held. Only verified DTLS records may update
// path health. Only a fresh reply to a local probe can keep an idle
// association alive. Neither a connection flag nor an old reply suffices.
void servicePaths(Endpoint remote, Dtls &tls);
enum class Delivery { Payload, Discard, Heartbeat };
Delivery verifiedRecord(Endpoint remote, const unsigned char *wire, unsigned size,
                        const unsigned char *plain, unsigned length, Dtls &tls);
// Proof for the fixed-width pre-DTLS admission exchange only.
bool admissionTag(Endpoint remote,const unsigned char *header,unsigned char *out);
bool bindKey(Endpoint remote,unsigned char *key,size_t length,uint64_t instance=0);
bool send(Endpoint remote,const unsigned char *data,size_t length,uint64_t instance=0);
int receive(Endpoint &from,unsigned char *buffer,int capacity);
}
