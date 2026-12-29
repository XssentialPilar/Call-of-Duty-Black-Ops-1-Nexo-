#include "bo1_type.h"
#include <win32/bo1_resource.h>
namespace NexoType {
#include "bo1_type_pages.inc"
struct Page {
    Material material{};
    MaterialTextureDef table{};
    GfxImage image{};
    IDirect3DTexture9 *texture{};
    bool failed{};
};
static Page pages[sizeof(typePages)/sizeof(*typePages)];
static void release(){
    for(auto &page:pages){
        if(page.texture)page.texture->Release();
        page=Page{};
    }
}
static const Material *sheet(const Font_s *font,unsigned letter,const Material *fallback){
    letter=NexoUtf::glyphKey(font,letter);
    if(letter<NexoUtf::mark)return fallback;
    const Metric *m=find(letter);
    auto *white=rgp.whiteMaterial;
    if(!m || m->page>=std::size(pages) || !dx.device || !white || white->textureCount!=1 ||
       !white->textureTable || !white->textureTable[0].u.image)return fallback;
    auto &p=pages[m->page];
    if(p.failed)return fallback;
    if(!p.texture){
        std::vector<unsigned char> mask;
        if(!NexoResource::inflate(typePages[m->page],mask,1024*1024) || mask.size()!=1024*1024){
            p.failed=true;return fallback;
        }
        IDirect3DTexture9 *tex=nullptr;
        if(FAILED(dx.device->CreateTexture(1024,1024,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&tex,nullptr))){
            p.failed=true;return fallback;
        }
        D3DLOCKED_RECT locked{};
        if(FAILED(tex->LockRect(0,&locked,nullptr,0))){tex->Release();p.failed=true;return fallback;}
        for(unsigned y=0;y<1024;++y){
            auto *row=reinterpret_cast<unsigned*>(static_cast<unsigned char*>(locked.pBits)+y*locked.Pitch);
            for(unsigned x=0;x<1024;++x)row[x]=0x00ffffffu|(unsigned(mask[y*1024+x])<<24);
        }
        if(FAILED(tex->UnlockRect(0))){tex->Release();p.failed=true;return fallback;}
        p.texture=tex;
        if(std::getenv("NEXO_QA_LAYOUT"))BO1_Trace(va("Font page %u ready",unsigned(m->page)));
    }
    // Never edit the renderer's shared white image or text materials.
    p.material=*white;
    p.material.info.name="nexo_type";
    p.table=white->textureTable[0];p.table.samplerState=0x72;
    p.image=*p.table.u.image;p.image.name="nexo_type";
    p.image.texture.map=p.texture;p.image.width=p.image.height=1024;
    p.image.levelCount=1;p.image.streaming=0;p.image.pixels=nullptr;
    p.table.u.image=&p.image;
    p.material.textureTable=&p.table;
    return &p.material;
}
}
