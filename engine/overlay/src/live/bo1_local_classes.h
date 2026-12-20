#pragma once
// The lobby resolves the permanent profile number. Network seat numbers may
// change when players leave or the local server rotates to its next map.
namespace LocalClasses {
    bool begin(int profile);
    const char *name(int index);
    bool privateEditor();
    void finish();
    void select(const int *profiles,int count);
    void apply(int networkPort,unsigned char *normal,unsigned char *global);
}
