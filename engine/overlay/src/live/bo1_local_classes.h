#pragma once
// The lobby resolves the permanent profile number. Network seat numbers may
// change when players leave or the local server rotates to its next map.
struct ddlState_t;
namespace LocalClasses {
    int preview(int controller,const char *slot,const ddlState_t &field,int current);
    bool begin(int profile);
    const char *name(int index);
    bool privateEditor();
    void finish();
    void select(const int *profiles,int count);
    // Supply disposable copies only, never the owner's saved classes.
    void filter(unsigned char *normal,unsigned char *global);
    void apply(int networkPort,unsigned char *normal,unsigned char *global);
}
