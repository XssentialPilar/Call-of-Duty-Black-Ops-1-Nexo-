// Included by ui_main.cpp in the local campaign only.
#include "bo1_intel.h"
#include <bgame/bg_misc.h>

namespace bo1intel {
static const File *selected;
static View view;
static Redactions masks;
static bool dragging;
static float lastX,lastY;
static bool fullscreen(const menuDef_t *menu) {
    return menu && menu->window.name && !I_stricmp(menu->window.name,"fullscreen_collectibles");
}
static void selectFile(const File *file) {
    selected=file;
    dragging=false;
    view={};
    masks.count=0;
    if(!file)return;
    auto *name=const_cast<char *>(file->table);
    auto *table=DB_FindXAssetHeader(ASSET_TYPE_STRINGTABLE,name,false,0).stringTable;
    if(table && table->values && !DB_IsXAssetDefault(ASSET_TYPE_STRINGTABLE,name))
        masks.load(*file,table->columnCount,table->rowCount,
            [table](int row,int column){return StringTable_GetColumnValueForRow(table,row,column);});
}
static bool key(UiContext *dc,int input,int down) {
    switch(input){
    case K_MOUSE1:
        // The native Back button still handles its own clicks.
        if(!down || dc->cursor.y>=432.f)return false;
        return true;
    case K_MOUSE2:
        if(!Key_IsDown(0,K_MOUSE1))return false;
        if(down==1)view.adjust(.2f);
        return true;
    case K_MWHEELUP: case K_PGUP: case K_KP_PLUS: case '=': case '+':
    case K_BUTTON_RSHLDR: case K_BUTTON_RTRIG:
        if(down)view.adjust(.2f);
        return true;
    case K_MWHEELDOWN: case K_PGDN: case K_KP_MINUS: case '-':
    case K_BUTTON_LSHLDR: case K_BUTTON_LTRIG:
        if(down)view.adjust(-.2f);
        return true;
    case K_UPARROW: case K_DPAD_UP: case K_APAD_UP: case 'w':
        if(down)view.dy+=.045f;
        return true;
    case K_DOWNARROW: case K_DPAD_DOWN: case K_APAD_DOWN: case 's':
        if(down)view.dy-=.045f;
        return true;
    case K_LEFTARROW: case K_DPAD_LEFT: case K_APAD_LEFT: case 'a':
        if(down)view.dx+=.045f;
        return true;
    case K_RIGHTARROW: case K_DPAD_RIGHT: case K_APAD_RIGHT: case 'd':
        if(down)view.dx-=.045f;
        return true;
    case K_HOME: case K_BUTTON_RSTICK:
        if(down)view={};
        return true;
    default:return false;
    }
}
static void drag(UiContext *dc) {
    const bool left=Key_IsDown(0,K_MOUSE1)!=0;
    const bool held=left && Menu_GetFocused(dc) && fullscreen(Menu_GetFocused(dc)) &&
        dc->isCursorVisible && (dragging || dc->cursor.y<432.f);
    if(held && dragging){
        if(Key_IsDown(0,K_MOUSE2))view.adjust((lastY-dc->cursor.y)*.01f);
        else{
            view.dx+=(dc->cursor.x-lastX)/640.f;
            view.dy+=(dc->cursor.y-lastY)/480.f;
        }
    }
    lastX=dc->cursor.x;
    lastY=dc->cursor.y;
    dragging=held;
}
// Only hold decoded numbers and immutable file IDs across frames. A zone
// transition can recycle the renderer's material and image objects.
static void draw() {
    const float w=scrPlaceFull.realViewportSize[0],h=scrPlaceFull.realViewportSize[1];
    if(!(w>0.f && h>0.f))return;
    auto *white=Material_RegisterHandle("white",7);
    if(!white)return;
    const float black[]={0.f,0.f,0.f,1.f},paper[]={1.f,1.f,1.f,1.f};
    CL_DrawStretchPicPhysical(0,0,w,h,0,0,1,1,black,white);
    const unsigned found=pieces(selected,bg_collectibles?bg_collectibles->current.string:nullptr);
    auto *asset=selected?const_cast<char *>(selected->name):nullptr;
    auto *page=asset?DB_FindXAssetHeader(ASSET_TYPE_MATERIAL,asset,false,0).material:nullptr;
    if(!page || DB_IsXAssetDefault(ASSET_TYPE_MATERIAL,asset) || (found!=7 && !masks.count)){
        char *msg=UI_SafeTranslateString("MENU_LOCKED");
        auto *font=UI_GetFontHandle(&scrPlaceFull,0,.4f);
        if(msg && font)UI_DrawText(&scrPlaceFull,msg,256,font,
            -.5f*UI_TextWidth(msg,0,font,.4f),0,2,2,.4f,paper,3);
        return;
    }
    drag(&UI_GetInfo(0)->uiDC);
    const Rect frame=view.fit(w,h);
    CL_DrawStretchPicPhysical(frame.x,frame.y,frame.w,frame.h,0,0,1,1,paper,page);
    const float k=frame.w/2048.f;
    for(int i=0;i<masks.count;++i){
        const Strip &bar=masks.rows[i];
        if(found&bar.bit)continue;
        const float x=frame.x+k*bar.x,right=frame.x+k*bar.right;
        const float y=frame.y+k*bar.y,top=frame.y+k*bar.top,thickness=k*bar.height;
        if(x>=w || right<=0 || (y>=h && top>=h) || (y+thickness<=0 && top+thickness<=0))continue;
        const float corners[4][2]={{x,y},{right,top},{right,top+thickness},{x,y+thickness}};
        R_AddCmdDrawQuadPic(corners,bar.rgba,white);
    }
    CL_DrawStretchPicPhysical(0,.90f*h,w,.10f*h,0,0,1,1,black,white);
}
}

void BO1_IntelSelect(const char *name) {
    bo1intel::selectFile(bo1intel::lookup(name));
}
