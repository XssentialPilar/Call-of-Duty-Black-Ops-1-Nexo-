#pragma once
// BO1 local client. The bytes in queued draw commands carry the player's
// choice. Render workers must never consult the current guest or controller.
namespace bo1pad {
enum Family { Xbox, DS3, DS4, DualSense, SwitchPro, JoyCon, SwitchPro2, JoyCon2, WiiUPro, WiiUGamePad, SteamDeck, SteamController, SteamController2, FamilyCount };
inline bool sony(Family f){return f>=DS3 && f<=DualSense;}
inline bool nintendo(Family f){return f>=SwitchPro && f<=WiiUGamePad;}
inline int rearKeys(Family f){
    return f==SteamDeck || f==SteamController2 || f==JoyCon || f==JoyCon2 ? 4 : f==SwitchPro2 || f==SteamController ? 2 : 0;
}
// Rear buttons are aliases of physical keys. The guide resolves their live bindings.
constexpr unsigned rearAlias[]={10,11,0,1};
inline bool joyPair(Family f){return f==JoyCon || f==JoyCon2;}
inline bool twinPads(Family f){return f==SteamDeck || f==SteamController2;}
constexpr int stride = (128*128+64*64+32*32+16*16)*4;
constexpr int xboxBase=28, fullTiles=xboxBase+24, legacyTiles=24+136;
constexpr int familyStride=32, tiles=legacyTiles+familyStride*(FamilyCount-SwitchPro);
constexpr int controlsBytes=(tiles-legacyTiles)*stride;
constexpr int smallStride=stride-128*128*4;
constexpr int atlasBytes=fullTiles*stride+(legacyTiles-fullTiles)*smallStride;
// Opaque eight-byte material token. Use separate banks for Xbox and
// extended PlayStation keys, keeping the original 28 tags compatible.
inline unsigned iconId(const char *p) {
    if(!p || p[0]!=1 || p[1]!='0' || p[2]!='0' || p[3]!='B' || p[4]!='P' || !p[5])return tiles;
    const unsigned letter=unsigned(p[6]-'A');
    if(p[5]=='S' && letter<28)return letter;
    if(p[5]=='X' && letter<24)return xboxBase+letter;
    if(p[5]>='a' && p[5]<='a'+(tiles-fullTiles-1)/26 && letter<26) {
        unsigned id=fullTiles+26*(p[5]-'a')+letter;
        if(id<tiles)return id;
    }
    return tiles;
}
inline bool tagged(const char *p) {return iconId(p)<tiles;}
inline void encode(unsigned id,char *out) {
    if(id>=tiles){*out=0;return;}
    out[0]='^';out[1]=1;out[2]=out[3]='0';out[4]='B';out[5]='P';
    out[6]=id<xboxBase?'S':id<fullTiles?'X':char('a'+(id-fullTiles)/26);
    out[7]=char('A'+(id<xboxBase?id:id<fullTiles?id-xboxBase:(id-fullTiles)%26));
    out[8]=0;
}
inline unsigned keyTile(Family type,unsigned key) {
    if(type>=SwitchPro && type<FamilyCount && key<familyStride)
        return legacyTiles+familyStride*(type-SwitchPro)+key;
    if(key>=24 || type>=FamilyCount)return tiles;
    if(type==Xbox)return xboxBase+key;
    if(type>=DS4 && (key==4 || key==5)) return 24+2*(type-DS4)+key-4;
    return key;
}
bool binding(int client,const char *cmd,char *out,int bank);
bool paint();
void afterPaint();
#ifdef KISAK_MP
bool wantsBackdrop();
extern bool nativeBackdrop;
#endif
#ifdef KISAK_SP
bool drawTitle(const char *caption,const float *color);
#endif
bool mouse(int x,int y);
bool key(int k,int down);
bool reserved(int port);
bool locked(int port);
int host();
int handoffPad();
void resumePad(int token);
void ensureBindings();
void applyLayout(bool sticks,bool migrate=false);
bool keyboard(bool intentional);
bool intent(int port);
Family detected(int port);
int detectedLayout(int port);
int motionState(int port);
bool toggleMotion(int port);
Family promptFamily(int port);
void light(int p,int seat,int health,bool damage,bool paused,bool foreground,unsigned long now);
void pulse(int port,unsigned short low,unsigned short high,unsigned long ms);
void triggerKick(int port,bool left,unsigned char force,unsigned long ms);
void closeDevices(bool owner=true);
void poll();
bool paused(int slot);
bool unanimous();
void clearVotes();
float pauseBlur(int slot);
bool flushProfiles();
void finishProfiles();
void stopFeedback();
bool pauseKey(int key,int down);
void drawPause(int slot);
void resetFrame();
void layoutPass(bool begin);
const char *modelName(int p);
void drawFrame(int slot);
void drawCompassRim(int slot);
const char *profileName(int slot);
void progressFrame();
bool testDevices(int port,bool down,bool start=false,int testButton=-1);
bool virtualInput(int port);
char *translate(char *text,char *buf,int cap);
void release();
}
