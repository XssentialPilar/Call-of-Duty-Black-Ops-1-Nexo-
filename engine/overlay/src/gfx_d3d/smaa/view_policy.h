#pragma once

namespace NexoSmaa {
// Carried alongside each front-end command buffer. Later local players may
// be submitted after an options update, but they share one presentation.
struct FrameOptions {
    unsigned frame = 0;
    int quality = 0;
    float sharpness = 0;
    int subjects[4]{};
    int slots[4] = {-1,-1,-1,-1};

    void begin(unsigned number,int mode,float sharp) {
        frame=number;
        quality=unsigned(mode)<=4 ? mode : 0;
        sharpness=sharp>=0.f && sharp<=1.f ? sharp : 0.f;
        for (auto &slot:slots) slot=-1;
    }
    int slotAt(unsigned number,unsigned index) const {
        return number==frame && index<4 ? slots[index] : -1;
    }
    int effective(bool multisampled) const {
        return multisampled ? 0 : quality;
    }
};

// One history per actual screen, independent of render submission order.
// Unsigned differences preserve continuity across frame and timer wrap.
struct HistoryStamp {
    unsigned frame = 0, time = 0;
    const void *world = nullptr;
    int client = -1;
    bool valid = false;
    bool reusable(unsigned number,unsigned now,const void *map,int owner,bool teleport) const {
        return valid && !teleport && number-frame==1u && now-time<=250u &&
            map==world && owner==client;
    }
    bool stale(unsigned number,int quality,int nextQuality) const {
        return valid && (number-frame>2u || quality!=nextQuality);
    }
};
}
