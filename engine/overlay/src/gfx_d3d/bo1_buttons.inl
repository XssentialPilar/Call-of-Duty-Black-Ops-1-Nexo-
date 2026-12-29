// Adapted from MW3 Native Split Screen, split_pad_icons.hpp.
// T5 uses its own material layout. Do not alter the live white material.
#include <ui/bo1_buttons.h>
#include "bo1_prompt_aa.h"
extern const char bo1PromptImage[]="bo1_prompt";
namespace bo1pad {
struct Icon {
    Material material{};
    MaterialTextureDef table{};
    GfxImage image{};
    IDirect3DTexture9 *texture{};
    bool failed{};
};
static Icon icons[tiles];
static void clearHD();
void release() {
    NexoType::release();
    clearHD();
    for (auto &i:icons) {
        if (i.texture) i.texture->Release();
        i=Icon{};
    }
}
static Material *getIcon(unsigned index) {
    auto *white=rgp.whiteMaterial;
    if (index>=tiles || !dx.device || !white || white->textureCount!=1 ||
        !white->textureTable || !white->textureTable[0].u.image) return nullptr;
    auto &i=icons[index];
    if (i.failed) return nullptr;
    if (!i.texture) {
        i.failed=true;
        char name[MAX_PATH]{};
        DWORD length=GetModuleFileNameA(nullptr,name,MAX_PATH);
        if (!length || length>=MAX_PATH) return nullptr;
        char *slash=strrchr(name,'\\');
        if (!slash || strcpy_s(slash+1, sizeof name-(slash+1-name),index>=legacyTiles?"NexoBO1\\BO1-Controls.bgra":"NexoBO1\\BO1-Prompts.bgra")) return nullptr;
        FILE *file=nullptr;
        if (fopen_s(&file,name,"rb") || !file) return nullptr;
        const bool extra=index>=legacyTiles,hd=extra || index<fullTiles;
        const int bytes=hd ? stride : smallStride;
        const int side0=hd ? 128 : 64;
        const int supplied=hd ? 4 : 3;
        const int levels=supplied+2;
        const long offset=extra ? (index-legacyTiles)*stride : index<fullTiles ? index*stride : fullTiles*stride+(index-fullTiles)*smallStride;
        unsigned char data[stride];
        bool ok=!fseek(file,0,SEEK_END) && ftell(file)==(extra?controlsBytes:atlasBytes) &&
            !fseek(file,offset,SEEK_SET) && fread(data,1,bytes,file)==bytes;
        fclose(file);
        if (!ok) return nullptr;
        IDirect3DTexture9 *texture=nullptr;
        if (FAILED(dx.device->CreateTexture(side0,side0,levels,0,D3DFMT_A8R8G8B8,
                    D3DPOOL_MANAGED,&texture,nullptr))) return nullptr;
        auto *p=data;
        for(int mip=0; mip<levels; ++mip) {
            D3DLOCKED_RECT lock{};
            if(FAILED(texture->LockRect(mip,&lock,nullptr,0))) {texture->Release();return nullptr;}
            int side=side0>>mip;
            if(mip>=supplied)reduceCoverage(p,2*side);
            for(int y=0;y<side;++y)
                memcpy(static_cast<unsigned char*>(lock.pBits)+y*lock.Pitch,p+y*side*4,4*side);
            smoothCoverage(static_cast<unsigned char*>(lock.pBits),lock.Pitch,side);
            if(mip+1<supplied)p+=4*side*side;
            if(FAILED(texture->UnlockRect(mip))) {texture->Release();return nullptr;}
        }
        i.texture=texture;
        i.failed=false;
        i.material=*white;
        i.material.info.name="bo1_prompt";
        i.table=white->textureTable[0];
        i.table.samplerState=0x72;
        i.image=*i.table.u.image;
        i.image.name=bo1PromptImage;
        i.image.texture.map=texture;
        i.image.width=i.image.height=static_cast<unsigned short>(side0);
        i.image.levelCount=static_cast<unsigned char>(levels);
        if(getenv("BO1_N4_QA")) {
            char note[64];snprintf(note,sizeof note,"MW3 icon=%u size=%d",index,side0);BO1_Trace(note);
        }
        i.image.streaming=0;
        i.image.pixels=nullptr;
        i.table.u.image=&i.image;
        i.material.textureTable=&i.table;
    }
    return &i.material;
}
}
