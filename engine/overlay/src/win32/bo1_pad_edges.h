#pragma once

namespace bo1pad::actions {
// Button events 0/1/2 are release, press and analog pressure update.
// A software repeat is internal to the text editor and never a new press.
enum Event { None=-1, Up=0, Down=1, Pressure=2, Repeat=3 };
enum Context { Play, Menu, Editor };

struct Button {
    unsigned deadline{};
    bool held{}, blocked{};
    Context owner{};

    // Custom layouts can bind a trigger directly to VIRTAXIS_ATTACK in
    // parallel to its button. Gate both paths through the same latch.
    bool blockAxis(bool editing, bool resync) const {
        return editing || resync || blocked || (held && owner!=Play);
    }

    Event sample(unsigned now, Context mode, float level, bool analog,
                 bool pressed, bool repeatable, bool resync) {
        // Triggers have already passed through the user's hardware deadzone.
        // Keep full gameplay travel and add a Schmitt threshold to UI taps.
        const bool touching = analog ? level>0.f : level>.5f;
        if(resync) {
            blocked=touching;
            held=false; // Key_ClearStates has released the old focus.
        }
        if(blocked) {
            blocked=touching && (!analog || level>.04f);
            return None;
        }
        if(held) {
            if(!touching || (analog && owner!=Play && level<=.04f)) {
                held=false;
                return Up;
            }
            if(owner!=mode) {
                // A held Done cannot confirm the following dialog or fire
                // on return to gameplay. Finish the original press exactly once.
                blocked=true;
                held=false;
                return Up;
            }
            if(mode==Editor && repeatable && now-deadline<0x80000000u) {
                deadline=now+100;
                return Repeat;
            }
            return analog && mode==Play ? Pressure : None;
        }
        if(analog && mode!=Play ? level<.15f : !pressed)return None;
        if(!touching)return None;
        owner=mode;
        deadline=now+400;
        held=true;
        return Down;
    }
};
struct Port {
    Button buttons[16]{};
    bool neutral{};
    void stick(float &x,float &y) {
        if(!neutral)return;
        if(x>-.25f && x<.25f && y>-.25f && y<.25f)neutral=false;
        x=y=0;
    }
};
}
