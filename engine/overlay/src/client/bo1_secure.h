#pragma once
#include "bo1_lan_protocol.h"

namespace NexoLan {
enum class SecureState { Off, Discovering, Password, Deriving, Handshake, Ready, Failed, Ended };

// Empty host password selects an open, encrypted (unauthenticated) session.
// Passwords are UTF-8 byte strings, up to 1 MiB, with no truncation.
bool secureHost(const char *password);
bool secureBegin(Endpoint peer, const char *expectedLabel = nullptr);
bool secureLabel(char (&label)[25]);
bool secureSubmit(const char *password);
SecureState secureState();
const char *secureError();
bool secureReady(Endpoint peer);
void secureTick();
void secureLimit(unsigned capacity);
void secureStop(bool keepRoute=false);

// Only win_net and the native room transport call these hooks. Endpoints
// use host byte order, as in the browser. Never fall back after a failure.
bool secureLocalTarget(Endpoint to,Endpoint from);
bool secureActive();
bool secureSend(Endpoint to,const unsigned char *data,size_t length);
int secureReceive(Endpoint from,unsigned char *data,int length,int capacity);
}
