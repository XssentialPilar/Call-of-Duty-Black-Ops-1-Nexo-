#pragma once
// Main-thread coordinator. Never clears the engine dirty bit itself: manual
// saves, quit and handoff can flush outstanding settings synchronously.
struct BO1SaveSchedule {
    enum Work { Idle, Preferences, Stats };
    unsigned firstDirty=0,lastStats=0;
    bool waiting=false,wasPlaying=false,wasPaused=false,statsDue=false;
    Work frame(unsigned now,bool dirty,bool playing,bool paused,bool multiplayer) {
        const bool boundary=(wasPlaying && !playing) || (playing && paused && !wasPaused);
        wasPlaying=playing;
        wasPaused=paused;
        if(multiplayer && (boundary || now-lastStats >= (playing && !paused ? 10000u : 4000u)))
            statsDue=true;
        if(!dirty)waiting=false;
        if(dirty && !waiting){firstDirty=now;waiting=true;}
        if(waiting && (boundary || now-firstDirty >= (playing && !paused ? 45000u : 1800u))){
            waiting=false;
            return Preferences;
        }
        // Never flush the two periodic stores on the same frame.
        if(statsDue){statsDue=false;lastStats=now;return Stats;}
        return Idle;
    }
};
