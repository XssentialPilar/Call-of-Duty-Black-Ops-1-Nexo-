#pragma once
#include "bo1_lan_protocol.h"

namespace NexoLan::Ice {
// Virtual addresses never enter Winsock. Only deliver datagrams from the ICE
// receive queue with these IDs. LAN scope and parsed IP addresses stay local.
constexpr Endpoint host{0xc0000201u,3074};
constexpr unsigned maxCode=1024;
enum class Phase { Idle, Gathering, Code, Checking, Connected, Failed, Pass, Receipt, Blocked };
bool begin(bool asHost,bool stun,const char *offer=nullptr);
Phase phase();
bool exportCode(char (&out)[maxCode]);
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
