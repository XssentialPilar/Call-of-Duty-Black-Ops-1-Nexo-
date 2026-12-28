#pragma once
#include "bo1_ingress.h"
#include <chrono>

namespace NexoLan::Ingress {
inline uint64_t dispatchMicros(){
    using namespace std::chrono;
    return uint64_t(duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count());
}
// PC has independent network pumps on the server and main threads. Keep
// their sustained quotas separate even if the server runs on the main thread.
inline thread_local Dispatch serverPump,clientPump;
inline thread_local Dispatch *currentPump=nullptr;
inline void beginDispatch(bool host){
    currentPump=host?&serverPump:&clientPump;
    currentPump->begin(dispatchMicros());
}
inline bool mayRead(){return currentPump && currentPump->available(dispatchMicros());}
inline bool account(uint32_t bytes){return currentPump && currentPump->charge(dispatchMicros(),bytes);}
}
