#pragma once
struct snd_play_context;
namespace PlayerAudio {
extern thread_local int shotTarget;
void assignShot(unsigned idx);
void traceListeners();
void prepareListeners(unsigned idx,bool enabled);
void resetListeners();
bool playShot(const snd_play_context &event);
struct Item { char name[200]; bool primary; };
void frame(bool requested,int count);
void scan();
int count();
unsigned revision();
int current(int seat);
const Item &item(int index);
void choose(int seat,int index);
bool error(int seat);
bool pending(int seat);
int level(int seat);
void adjust(int seat,int direction);
void finish();
bool separate(int firstEntity,int secondEntity);
void testUnplug(int seat);
bool testState(int step);
}
