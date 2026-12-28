// Synthetic buffers only. No sound card, driver or Windows settings are touched.
#include "../src/backends/device.h"
#include "../src/backends/winobjects.h"
#include <cassert>
#include <cstdio>
#include <memory>
#include <vector>
using namespace spatial24::output_detail;

static void queue(unsigned channels) {
    auto q=std::make_unique<Queue>();
    q->channels=channels;
    q->head=q->tail=0xfffffc00u;
    std::vector<float> pcm(480*channels);
    unsigned number=0,received=0;
    auto sample=[](unsigned frame,unsigned c){return float((frame+c*3)%129)/200.f;};
    for(unsigned block=0;block<80;++block){
        for(unsigned f=0;f<480;++f)for(unsigned c=0;c<channels;++c)
            pcm[f*channels+c]=sample(number+f,c);
        number+=480;
        assert(q->put(pcm.data(),480));
        if(block<1)continue;
        assert(q->render(480,[&](unsigned i,unsigned c,float x,unsigned){
            assert(x==sample(received+i,c));
        }));
        received+=480;
    }
    assert(q->depth()==480);
    assert(!q->put(nullptr,1) && !q->put(pcm.data(),513));
    for(unsigned i=0;i<32;++i)q->put(pcm.data(),480);
    assert(q->failed && q->lost && q->depth()<=capacity);
}
// +/-208 ppm between devices over a synthetic two-minute session.
static void drift(int extra){
    auto q=std::make_unique<Queue>();
    q->channels=2;
    float pcm[481*2];
    std::fill_n(pcm,481*2,.25f);
    assert(q->put(pcm,480));
    for(unsigned i=0;i<12000;++i){
        const unsigned n=i%10==9?unsigned(480+extra):480;
        assert(q->put(pcm,n));
        assert(q->render(480,[](unsigned,unsigned,float x,unsigned){assert(x==.25f);}));
    }
    assert(!q->lost && !q->failed && q->depth()>100 && q->depth()<860);
    assert(q->correction*extra>.0001 && q->correction*extra<=.0005);
}
static void formats(){
    BYTE sample[8]={};
    encode(sample,Format::I24,-1.f);
    assert(sample[0]==0 && sample[1]==0 && sample[2]==128);
    encode(sample,Format::High24,.5f);
    assert(sample[2]==0 && sample[3]==64);
    encode(sample,Format::Low24,.5f);
    assert(sample[2]==64 && sample[3]==0);
    encode(sample,Format::I32,1.f);
    assert(sample[0]==255 && sample[3]==127);
    assert(asioFormat(32)==Format::Invalid);
    auto f=wave(128,Format::High24,0);
    assert(f.Format.nBlockAlign==512 && f.Format.nAvgBytesPerSec==24576000);
    assert(f.Samples.wValidBitsPerSample==24 && !f.dwChannelMask);
    assert(wave(8,Format::Float,speakerMask(8)).dwChannelMask==0x63f);
}
static void banks(){
    auto s=std::make_unique<Session>();
    s->period=256;
    s->audio.channels=24;
    float ports[2][24][256]{};
    for(unsigned c=0;c<24;++c){
        s->formats[c]=Format::Float;
        for(unsigned i=0;i<2;++i)s->pins[c].bank[i]=ports[i][c];
    }
    std::vector<float> b(512*24);
    for(unsigned i=0;i<b.size();++i)b[i]=float(i%24+1)/32.f;
    assert(s->audio.put(b.data(),512));
    assert(s->audio.put(b.data(),512));
    s->writeBank(1);
    for(unsigned c=0;c<24;++c)assert(ports[1][c][240]==b[c] && ports[0][c][200]==0);
    s->writeBank(2);
    assert(s->audio.failed);
}
static void objects(){
    using namespace spatial24::objects_detail;
    auto scene=std::make_unique<Scene>();
    scene->audio.channels=128;
    scene->audio.head=scene->audio.tail=0xfffffff0;
    std::vector<float> pcm(480*128,.25f),xyz(120*3);
    xyz[119*3]=-1.f;
    assert(!scene->put(pcm.data(),480,xyz.data(),121));
    assert(scene->put(pcm.data(),480,xyz.data(),120));
    xyz[119*3]=1.f;
    assert(scene->put(pcm.data(),480,xyz.data(),120));
    assert(scene->pull(480));
    assert(scene->current.count==120 && scene->current.position[119].x==-1.f);
    assert(scene->planes[127][0]==.25f);
    assert(scene->put(pcm.data(),480,nullptr,0));
    assert(scene->pull(480));
    assert(scene->current.position[119].x==1.f);
    assert(scene->pull(480));
    assert(!scene->current.count && scene->planes[127][0]==0.f && scene->planes[7][479]==.25f);
    assert(speakers[4]==AudioObjectType_BackLeft && speakers[6]==AudioObjectType_SideLeft);
    spatial24::WinObjects sink;
    assert(!sink.healthy() && !sink.objects() && !sink.push(nullptr,0,nullptr,0));
}
int main(){
    for(unsigned count:{2,8,24,32,64,128})queue(count);
    formats();banks();objects();drift(-1);drift(1);
    spatial24::Device d;
    assert(!d.start(true,L"",24,48000) && !d.start(false,nullptr,129,48000));
    assert(!d.healthy() && !d.push(nullptr,0) && !d.latencyFrames());
    d.stop();
    puts("PASS output queue, wrap, 2/8/24/32/64/128 channels, drift, overload, planar ASIO banks, positional metadata, PCM and lifecycle");
}
