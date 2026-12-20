#pragma once
#include "splitscreen.h"
namespace PlayerDisplay {
struct Screen {
    char name[80], port[24];
    int number, width, height;
    bool main;
};
int count();
const Screen &screen(int i);
int current(int seat);
unsigned revision();
bool error();
void scan();
void testOutputs(int n);
void testPhoto(int id);
void choose(int seat,int index);
bool frame(bool split,bool requested,int seats,int w,int h);
void detach();
int pointerWidth(int fallback);
int pointerHeight(int fallback);
void tag(const void *frame,int view,int slot);
bool bounds(int w,int h,int slot,int seats,LocalClientViewport *rect);
}
