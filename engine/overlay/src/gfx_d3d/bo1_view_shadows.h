#pragma once
#include "r_rendercmds.h"
#include "r_draw_method.h"
#include <cstring>
#ifdef BO1_LOCAL_MODULES
#include <win32/bo1_local.h>
#include <win32/native4_qa.h>
#endif

extern GfxBackEndData s_backEndData[2];

namespace SplitShadows
{
    // Per submission, not per player or wall-clock frame. No new render targets.
    // The renderer consumes one backend buffer while the frontend fills the other.
    struct State
    {
        unsigned mask[8];
        unsigned count;
        unsigned lightCount;
        unsigned emissiveCount;
        unsigned emissiveIndex;
        int emissiveDrawCount;
        GfxDrawSurf *emissiveDraws;
        GfxLight emissive;
        GfxSunShadow sun;
        GfxSpotShadow spots[4];

        void capture(const GfxBackEndData &data)
        {
            std::memcpy(mask, data.shadowableLightHasShadowMap, sizeof mask);
            count = data.spotShadowCount;
            lightCount = data.shadowableLightCount;
            emissiveCount = data.emissiveSpotLightCount;
            if (emissiveCount)
            {
                emissive = data.emissiveSpotLight;
                emissiveIndex = data.emissiveSpotLightIndex;
                emissiveDrawCount = data.emissiveSpotDrawSurfCount;
                emissiveDraws = data.emissiveSpotDrawSurfs;
            }
            sun = data.sunShadow;
            std::memcpy(spots, data.spotShadows, count * sizeof spots[0]);
        }
        void apply(GfxBackEndData &data, bool technique) const
        {
            const bool different = technique && (data.shadowableLightCount != lightCount ||
                std::memcmp(mask, data.shadowableLightHasShadowMap, sizeof mask) != 0);
            // Only selected primary lights get their tile index changed.
            for (unsigned i=0; i<data.spotShadowCount; ++i)
                data.shadowableLights[data.spotShadows[i].shadowableLightIndex].spotShadowIndex = ~0u;
            std::memcpy(data.shadowableLightHasShadowMap, mask, sizeof mask);
            data.spotShadowCount = count;
            data.shadowableLightCount = lightCount;
            data.emissiveSpotLightCount = emissiveCount;
            if (emissiveCount)
            {
                data.emissiveSpotLight = emissive;
                data.emissiveSpotLightIndex = emissiveIndex;
                data.emissiveSpotDrawSurfCount = emissiveDrawCount;
                data.emissiveSpotDrawSurfs = emissiveDraws;
            }
            data.sunShadow = sun;
            std::memcpy(data.spotShadows, spots, count * sizeof spots[0]);
            for (unsigned i=0; i<count; ++i)
                data.shadowableLights[spots[i].shadowableLightIndex].spotShadowIndex = i;
            if (different)
                R_UpdateDrawMethod(&data);
        }
    };

    struct Frame
    {
        State host;
        State view[3];
        unsigned ready;
    };

    inline Frame frames[2]{};
    inline Frame &frame(const GfxBackEndData *data)
    {
        return frames[data == &s_backEndData[1]];
    }

    // The world is shared by local clients. Shadow fading and map volumes
    // are properties of the camera that built the lists.
    inline int guestSeat = 0; // frontend only
    inline bool guestSpots = true;
    inline bool baseline()
    {
#ifdef BO1_LOCAL_MODULES
        static const bool active = N4_BackgroundTest() && std::getenv("NEXO_QA_TIMING")
            && std::getenv("NEXO_QA_SHADOW_BASE");
        return active;
#else
        return false;
#endif
    }

    // Called only between worker fences in R_RenderSharedGuestView.
    inline void beginGuest(GfxBackEndData &data, unsigned primaryCount, int seat, bool spots)
    {
        Frame &f = frame(&data);
        if (!f.ready)
            f.host.capture(data);
        guestSeat = seat;
        guestSpots = spots;
        // The emissive spot is culled again against this guest's frustum.
        data.shadowableLightCount = primaryCount;
        data.emissiveSpotLightCount = 0;
        data.spotShadowCount = 0;
        data.sunShadow.sunShadowCount = 0;
        std::memset(data.shadowableLightHasShadowMap,0,sizeof data.shadowableLightHasShadowMap);
    }
    inline void endGuest(GfxBackEndData &data)
    {
        Frame &f = frame(&data);
        const unsigned i = data.viewInfoIndex;
        if (i>0 && i<4 && data.viewInfo[i].dynamicShadowType == SHADOW_MAP)
        {
            f.view[i-1].capture(data);
            f.ready |= 1u<<i;
        }
        f.host.apply(data,false);
        guestSeat = 0;
        guestSpots = true;
    }

    // D3D9 issues all passes for a view sequentially. Bind only the CPU
    // metadata for that pass. Commands reference the original frame arena.
    class DrawScope
    {
        GfxBackEndData *bound = nullptr;
    public:
        DrawScope(const GfxBackEndData *data, const GfxViewInfo *view)
        {
            if (view == data->viewInfo || view->isMissileCamera || !data->splitscreen ||
                view->dynamicShadowType != SHADOW_MAP)
                return;
            Frame &f = frame(data);
            for (unsigned i=1; i<data->viewInfoCount && i<4; ++i)
            {
                if (view != &data->viewInfo[i] || !(f.ready & (1u<<i))) continue;
                bound = &s_backEndData[data == &s_backEndData[1]];
                f.view[i-1].apply(*bound,true);
                break;
            }
        }
        ~DrawScope() { if (bound) frame(bound).host.apply(*bound,true); }
        DrawScope(const DrawScope &) = delete;
        DrawScope &operator=(const DrawScope &) = delete;
    };

#ifdef BO1_LOCAL_MODULES
    inline void trace(const GfxBackEndData *data, const GfxViewInfo *view, bool sun, int size)
    {
        static const bool active = N4_BackgroundTest() && std::getenv("NEXO_QA_SHADOWS");
        if (!active) return;
        unsigned index = 0;
        while (index<data->viewInfoCount && view!=&data->viewInfo[index]) ++index;
        if (index>=4) return;
        static unsigned counts[4]{};
        if (counts[index]++ % 90) return;
        const auto &v = view->displayViewport;
        unsigned casters = 0, spotSize = 0;
        for (unsigned i=0; i<data->spotShadowCount; ++i)
        {
            casters += view->drawList[10+i].drawSurfCount;
            const auto &spot = data->spotShadows[i];
            spotSize = spot.viewport.width;
            if (!spot.image || spot.light!=&data->shadowableLights[spot.shadowableLightIndex] ||
                spot.light->spotShadowIndex!=i)
                N4_TestFailure("Invalid per-view shadow tile");
        }
        char line[320];
        std::snprintf(line,sizeof line,
            "GFX shadows view=%u frame=%u rect=%d,%d,%dx%d sun=%d size=%d near=%u far=%u spots=%u tile=%u casters=%u",
            index, data->frameCount, v.x,v.y,v.width,v.height,int(sun),size,
            sun ? view->drawList[8].drawSurfCount : 0u, sun ? view->drawList[9].drawSurfCount : 0u,
            data->spotShadowCount,spotSize,casters);
        BO1_Trace(line);
    }
#endif
}
