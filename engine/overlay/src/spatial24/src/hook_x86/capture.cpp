#include "transport.h"
static_assert(sizeof(void*)==4);
using namespace spatial24;
extern "C" __declspec(dllexport) Bridge* __cdecl openStream(const wchar_t* folder,const wchar_t* path,unsigned abi,unsigned bytes){
    if(!folder||!path||abi!=Ring::version||bytes!=sizeof(Captured))return nullptr;
    Bridge *b=new(std::nothrow) Bridge;
    if(!b)return nullptr;
    try{if(b->start(folder,path))return b;}catch(...){}
    b->stop();delete b;return nullptr;
}
extern "C" __declspec(dllexport) int __cdecl sendStream(Bridge* b,const Captured* tap,unsigned count,unsigned frames,float gain) noexcept {
    return b&&tap&&b->submit(tap,count,frames,gain);
}
extern "C" __declspec(dllexport) void __cdecl closeStream(Bridge* b){
    if(b){b->stop();delete b;}
}
