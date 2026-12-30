#define NOMINMAX
#include <windows.h>
#include <d3d9.h>
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <random>
#include "gfx_d3d/bo1_ps_batch.h"

int main(){
    static_assert(sizeof(void *)==4);
    using bo1dx::PixelRows;
    std::mt19937 rand(418);
    float source[224][4];
    for(auto &row:source)for(float &v:row)v=float(rand()%65536)/65536.f;
    float expected[224][4]{},actual[224][4]{};
    auto write=[&](unsigned dest,const float *data,unsigned rows){
        assert(rows && rows<=16 && dest+rows<=224);
        std::memcpy(actual[dest],data,rows*16);
    };
    for(int pass=0;pass<50000;++pass){
        PixelRows rows;
        unsigned dest=rand()%224;
        const unsigned count=rand()%152;
        for(unsigned i=0;i<count;++i){
            if(dest==224 || rand()%7==0)dest=rand()%224;
            const auto *data=source[rand()%224];
            if(rand()%8){
                std::memcpy(expected[dest],data,16);
                rows.append(dest,data,write);
            }
            ++dest;
        }
        rows.flush(write);
        assert(!std::memcmp(expected,actual,sizeof actual));
    }
    auto win=CreateWindowW(L"STATIC",L"QA",WS_POPUP,0,0,64,64,nullptr,nullptr,GetModuleHandle(nullptr),nullptr);
    auto *factory=Direct3DCreate9(D3D_SDK_VERSION);
    if(!win || !factory)return 2;
    D3DPRESENT_PARAMETERS pp{};
    pp.BackBufferWidth=pp.BackBufferHeight=64;
    pp.Windowed=TRUE;pp.hDeviceWindow=win;pp.SwapEffect=D3DSWAPEFFECT_DISCARD;
    IDirect3DDevice9 *device=nullptr;
    if(FAILED(factory->CreateDevice(0,D3DDEVTYPE_HAL,win,D3DCREATE_HARDWARE_VERTEXPROCESSING|
                       D3DCREATE_MULTITHREADED,&pp,&device)))return 3;
    D3DADAPTER_IDENTIFIER9 adapter{};factory->GetAdapterIdentifier(0,0,&adapter);
    std::printf("PASS 50000 mixed passes. HAL %s\n",adapter.Description);
    LARGE_INTEGER hz;QueryPerformanceFrequency(&hz);
    auto run=[&](bool batch,int n){
        LARGE_INTEGER start,end;
        unsigned calls=0;
        auto send=[&](unsigned dest,const float *data,unsigned rows){
            HRESULT r=device->SetPixelShaderConstantF(dest,data,rows);
            assert(SUCCEEDED(r));++calls;
        };
        QueryPerformanceCounter(&start);
        for(int i=0;i<n;++i){
            PixelRows rows;
            for(unsigned k=0;k<12;++k){
                const auto *src=source[(k+unsigned(i))%224];
                const unsigned reg=k+(k/4)*8;
                if(batch)rows.append(reg,src,send);
                else send(reg,src,1);
            }
            rows.flush(send);
        }
        QueryPerformanceCounter(&end);
        assert(calls==(batch?3u:12u)*n);
        for(unsigned k=0;k<12;++k){
            float out[4];
            const unsigned reg=k+(k/4)*8;
            HRESULT r=device->GetPixelShaderConstantF(reg,out,1);
            assert(SUCCEEDED(r) && !std::memcmp(out,source[(k+n-1)%224],16));
        }
        return double(end.QuadPart-start.QuadPart)*1000000/hz.QuadPart/n;
    };
    run(false,500);run(true,500);
    double a[11],b[11];
    for(int i=0;i<11;++i){
        if(i&1){a[i]=run(false,20000);b[i]=run(true,20000);}
        else {b[i]=run(true,20000);a[i]=run(false,20000);}
    }
    std::sort(a,a+11);std::sort(b,b+11);
    std::printf("PASS D3D9 12 -> 3 calls, CPU median us/pass %.4f -> %.4f\n",a[5],b[5]);
    device->Release();factory->Release();DestroyWindow(win);
}
