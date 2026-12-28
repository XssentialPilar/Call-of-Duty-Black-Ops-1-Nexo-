#include "../r_dobj_skin.h"
#include "../r_buffers.h"
#include <new>
namespace NexoMotion {
// The engine packs surface offsets in units of four bytes. Keep the stable
// scene entity alongside each front-end buffer; gfxEntIndex is transient.
struct Owner {unsigned frame,key;};
static Owner owners[2][65536];
void identify(const GfxBackEndData *data,unsigned offset,unsigned entity){
    const auto &s=submitted[bank(data)];
    if(!s.o.mode || !s.o.objects || s.frame!=unsigned(data->frameCount) || offset>=65536)return;
    owners[bank(data)][offset]={unsigned(data->frameCount),entity};
}
struct MotionVertex {Point p,prior;};
struct PoseCache {
    struct Entry {const XSurface *surface;unsigned key,start;unsigned short count;};
    Entry entries[512];
    Point points[65536];
    unsigned count,used;
    void begin(){count=used=0;}
    const Point *find(const XSurface *surf,unsigned key)const{
        for(unsigned i=0;i<count;i++){
            auto &a=entries[i];
            if(a.key==key && a.surface==surf && a.count==surf->vertCount)return points+a.start;
        }
        return nullptr;
    }
};
struct Models {
    PoseCache history[2];
    MotionVertex scratch[8192];
    unsigned which,rigids,skins;
    void reset(){which=rigids=skins=0;history[0].begin();history[1].begin();}
    bool apply(const GfxBackEndData *data,const GfxViewInfo *view,ObjectProbe *probe){
        which^=1;
        auto &now=history[which];
        auto &before=history[which^1];
        now.begin();rigids=skins=0;
        const auto &lit=view->drawList[DRAWLIST_LIT];
        if(!lit.drawSurfs)return true;
        for(unsigned i=0;i<lit.drawSurfCount && now.count<512;i++){
            const auto &f=lit.drawSurfs[i].fields;
            if(f.surfType<SF_XMODEL_RIGID || f.surfType>SF_XMODEL_SKINNED)continue;
            const unsigned idx=unsigned(f.objectId),offset=idx*4;
            const auto &id=owners[bank(data)][idx];
            // R_TessXModelRigidSkinnedDrawSurfList also uses the model's
            // original vertices and the rigid placement, despite offset -1.
            const bool rigid=f.surfType!=SF_XMODEL_SKINNED;
            const auto bytes=rigid?sizeof(GfxModelRigidSurface):sizeof(GfxModelSkinnedSurface);
            if(id.frame!=unsigned(data->frameCount) || id.key==2047 || id.key==65535 ||
               offset+bytes>sizeof(data->surfsBuffer))continue;
            auto &m=*reinterpret_cast<const GfxModelSkinnedSurface*>(data->surfsBuffer+offset);
            if(m.info.gfxEntIndex>=256 || (m.info.gfxEntIndex && (data->gfxEnts[m.info.gfxEntIndex].renderFxFlags&2)))continue;
            auto *x=m.xsurf;
            if(!x||!x->vertCount||!x->triCount||!x->triIndices||x->vertCount>8192||
                now.used+x->vertCount>65536)continue;
            const unsigned key=id.key*256+m.info.dobjModelIndex;
            if(now.find(x,key))continue;
            const Point *old=before.find(x,key);
            Point *dst=now.points+now.used;
            if(rigid){
                if(!x->verts0)continue;
                const auto &t=reinterpret_cast<const GfxModelRigidSurface*>(&m)->placement;
                const auto &q=t.base.quat;
                const auto &p=t.base.origin;
                for(unsigned j=0;j<x->vertCount;j++){
                    const auto &v=x->verts0[j].xyz;
                    float a=2*(q[1]*v[2]-q[2]*v[1]),b=2*(q[2]*v[0]-q[0]*v[2]),c=2*(q[0]*v[1]-q[1]*v[0]);
                    dst[j]={p[0]+t.scale*(v[0]+q[3]*a+q[1]*c-q[2]*b),
                            p[1]+t.scale*(v[1]+q[3]*b+q[2]*a-q[0]*c),
                            p[2]+t.scale*(v[2]+q[3]*c+q[0]*b-q[1]*a)};
                }
            }else{
                // These positions already contain the engine's complete bone
                // palette deformation. Never treat a cache offset as a pointer.
                const GfxPackedVertex *src=nullptr;
                if(m.skinnedCachedOffset>=0){
                    auto *vb=data->skinnedCacheVb;
                    if(!vb||!vb->verts||size_t(m.skinnedCachedOffset)>vb->used ||
                        x->vertCount*sizeof(GfxPackedVertex)>vb->used-m.skinnedCachedOffset)continue;
                    src=reinterpret_cast<const GfxPackedVertex*>(vb->verts+m.skinnedCachedOffset);
                }else if(m.skinnedCachedOffset==-1 && data->tempSkinBuf){
                    uintptr_t base=reinterpret_cast<uintptr_t>(data->tempSkinBuf);
                    uintptr_t at=reinterpret_cast<uintptr_t>(m.skinnedVert);
                    if(at<base || at-base>data->tempSkinPos ||
                       x->vertCount*sizeof(GfxPackedVertex)>data->tempSkinPos-(at-base))continue;
                    src=m.skinnedVert;
                }
                if(!src)continue;
                const auto &offset3=view->sceneDef.viewOffset; // shared even for guest cameras
                for(unsigned j=0;j<x->vertCount;j++)dst[j]=skinWorld(src[j].xyz,offset3);
            }
            now.entries[now.count++]={x,key,now.used,x->vertCount};
            now.used+=x->vertCount;
            if(!old || !memcmp(dst,old,x->vertCount*sizeof(Point)))continue; // New spawn, model or LOD uses camera velocity.
            float a=dst->x-old->x,b=dst->y-old->y,c=dst->z-old->z;
            if(!(a*a+b*b+c*c<256.f*256.f))continue;
            for(unsigned j=0;j<x->vertCount;j++)scratch[j]={dst[j],old[j]};
            unsigned j=0;
            for(;j<3u*x->triCount;j++)if(x->triIndices[j]>=x->vertCount)break;
            if(j<3u*x->triCount)continue;
            const bool inspect=probe && probe->begin(rigid);
            if(FAILED(dx.device->DrawIndexedPrimitiveUP(D3DPT_TRIANGLELIST,0,x->vertCount,x->triCount,
                x->triIndices,D3DFMT_INDEX16,scratch,sizeof(MotionVertex))))return false;
            if(inspect)probe->end(rigid);
            if(rigid)++rigids;else ++skins;
        }
        return true;
    }
};
}
