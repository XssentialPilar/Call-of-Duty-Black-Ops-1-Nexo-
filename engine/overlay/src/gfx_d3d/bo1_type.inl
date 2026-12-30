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


// Normal and bold in the PC gamefonts atlas pack the last ink row of the
// acute directly against the cap. Reuse the matching base quad, then move
// just the accent up one source row. Both stay on the original material.
// A different atlas, font or rotation keeps the native quad unchanged.
static bool separateAcute(const Font_s *font,const Glyph *g,unsigned letter,
                          const Material *material,float x,float y,float w,
                          float sx,float sy,unsigned color,bool snap) {
    if(letter<0xc1 || letter>0xdd || !g || g->letter!=letter ||
       g->pixelHeight!=26 || g->y0!=-31 || font->pixelHeight!=33 ||
       font->glyphCount<96 || !font->fontName || !(sx>0 && sy>0))return false;
    unsigned base;
    switch(letter){
        case 0xc1:base='A';break;
        case 0xc9:base='E';break;
        case 0xcd:base='I';break;
        case 0xd3:base='O';break;
        case 0xda:base='U';break;
        case 0xdd:base='Y';break;
        default:return false;
    }
    if((strcmp(font->fontName,"fonts/normalFont") && strcmp(font->fontName,"fonts/boldFont")) ||
       fabsf((g->t1-g->t0)*1024.f-26.f)>.01f)return false;
    const auto &body=font->glyphs[base-32];
    if(body.letter!=base || body.pixelHeight!=22 || body.y0!=-27 ||
       (base!='I' && (g->dx!=body.dx || g->x0!=body.x0 || g->pixelWidth!=body.pixelWidth)))
        return false;
    // x already carries the extra I side bearing. Align using the same
    // baseline as an unaccented neighbour, including fractional UI scales.
    float top=y+(body.y0-g->y0)*sy;
    if(snap)top=floorf(top+.5f);
    RB_DrawStretchPicRotate(material,x,top,w,body.pixelWidth*sx,body.pixelHeight*sy,
        body.s0,body.t0,body.s1,body.t1,0,1,color,GFX_PRIM_STATS_HUD);
    const float end=g->t0+4.f/1024.f; // last accent texel centre, before the body
    RB_DrawStretchPicRotate(material,x,top-5.f*sy,w,g->pixelWidth*sx,4.5f*sy,
        g->s0,g->t0,g->s1,end,0,1,color,GFX_PRIM_STATS_HUD);
    return true;
}
}
