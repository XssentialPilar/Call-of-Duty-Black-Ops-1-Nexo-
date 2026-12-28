// No running audio engine or physical device. Validate the XAudio2
// producer/consumer boundary, sample placement and error signalling.
#include "../src/backends/xa2.h"
#include <bit>
#include <memory>
#include <cstdio>
#include <cassert>
using namespace spatial24;
int main(){
    Native sink;
    assert(!sink.start(0) && !sink.start(9) && !sink.healthy());
    assert(!sink.push(nullptr,0) && !sink.latencyFrames() && !sink.droppedFrames());
    for(unsigned n=1;n<=8;++n){
        assert(unsigned(std::popcount(native_detail::mask(n)))==n);
        auto s=std::make_unique<native_detail::Stream>();
        s->audio.channels=n;
        float data[256*8]{};
        for(unsigned i=0;i<256*n;++i)data[i]=float(i%n+1)/16;
        s->banks[0][0]=1;
        s->fill(s->banks[0]);
        assert(!s->banks[0][0]);
        for(unsigned i=0;i<4;++i)assert(s->audio.put(data,256));
        s->fill(s->banks[1]);
        assert(s->audio.depth()==544);
        for(unsigned i=0;i<480*n;++i)assert(s->banks[1][i]==data[i%n]);
        s->OnCriticalError(E_FAIL);
        assert(!s->audio.put(data,128));
    }
    puts("PASS XAudio2 1..8 masks, SPSC 256 to 480, silence and driver failover flag");
}
