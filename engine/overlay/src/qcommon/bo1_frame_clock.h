#pragma once
// Time is expressed in QPC ticks. Only the main thread owns the cadence.
struct BO1Cadence {
    long long deadline=0, last=0, carry=0;
    int hz=0;
    bool synced=false;
    long long remaining(long long now, long long freq, int rate, bool sync) const {
        if(rate<=0 || rate!=hz || sync!=synced || now<last || deadline<=now) return 0;
        const long long left=deadline-now;
        // The render thread already waited for vertical blank. Ignore a
        // narrow phase error, but keep the limiter if Present did not block.
        if(sync && left<=freq/rate/10) return 0;
        return left;
    }
    void advance(long long now, long long freq, int rate, bool sync) {
        if(rate<=0){ *this={}; return; }
        const long long step=freq/rate;
        // Re-anchor after a miss or a mode change. Never pay off missed
        // frames with a burst of simulation or a queue of short deadlines.
        if(rate!=hz || sync!=synced || now<last || now-deadline>step/4){
            deadline=now;
            carry=0;
        }
        hz=rate;
        synced=sync;
        last=now;
        deadline+=step;
        carry+=freq%rate;
        if(carry>=rate){ ++deadline; carry-=rate; }
    }
};
#ifdef _WIN32
#include <windows.h>
struct BO1Clock {
    long long hz, origin;
    BO1Clock() {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        hz=f.QuadPart;
        origin=read();
    }
    static long long read() {
        LARGE_INTEGER v;
        QueryPerformanceCounter(&v);
        return v.QuadPart;
    }
    unsigned millis(long long now) const {
        return unsigned((now-origin)*1000/hz);
    }
    static const BO1Clock& get() {
        static const BO1Clock clock;
        return clock;
    }
};
#endif
