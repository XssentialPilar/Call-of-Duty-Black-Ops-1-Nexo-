// Secondary identity for the unencrypted PC T5 container only. The complete
// XFile (including its 36-byte header) must match the reference for this path.
namespace ContentFF {
struct Reference {
    std::string_view path;
    unsigned expanded;
    Byte digest[32];
};
#include "content_ff_digests.h"
static_assert(std::size(references)==std::size(NexoContent::files));
static_assert([]{
    for(size_t i=0;i<std::size(references);++i){
        const auto &ref=references[i];
        const auto &f=NexoContent::files[i];
        if(!f.map){
            if(ref.expanded)return false;
        }else if(ref.path!=f.path || ref.expanded<52 || ref.expanded>128u*1024*1024)return false;
    }
    return true;
}());

static constexpr unsigned maxBytes(size_t i){
    if(i>=std::size(references))return 0;
    const unsigned n=references[i].expanded;
    // Allow DEFLATE's stored blocks and framing overhead even for encoders
    // with small buffers. Always enforce the exact expanded size below.
    return n ? n + (n>>3) + (n>>6) + 64 : 0;
}

// Called on the content worker at offset zero. The caller holds the same
// read handle and rechecks its identity before publishing the result.
static State verify(HANDLE file,size_t i,unsigned length,Byte *block){
    constexpr Byte signature[]={'I','W','f','f','u','1','0','0',0xd9,1,0,0};
    constexpr unsigned chunk=128u*1024;
    if(length<20 || length>maxBytes(i))return State::invalid;
    const auto &ref=references[i];
    Byte *out=block+chunk; // two halves of the worker's existing 256 KiB
    auto read=[file](Byte *dest,DWORD count){
        DWORD n=0;
        return !quit.load() && ReadFile(file,dest,count,&n,nullptr) && n==count;
    };
    if(!read(block,sizeof signature))return State::retry;
    if(std::memcmp(block,signature,sizeof signature))return State::invalid;
    Hash hash;
    z_stream z{};
    if(!hash.start() || inflateInit(&z)!=Z_OK)return State::retry;
    struct Cleanup {
        z_stream *stream;
        ~Cleanup(){inflateEnd(stream);}
    } cleanup{&z};
    unsigned remaining=length-static_cast<unsigned>(sizeof signature);
    unsigned expected=ref.expanded;
    for(;;){
        if(quit.load())return State::retry;
        if(!z.avail_in && remaining){
            const unsigned n=(std::min)(chunk,remaining);
            if(!read(block,n))return State::retry;
            z.next_in=block;
            z.avail_in=n;
            remaining-=n;
        }
        // Allow a single extra byte to distinguish an oversized stream from
        // the final DEFLATE marker and checksum at an exact chunk boundary.
        const unsigned capacity=(std::min)(chunk,expected+1);
        z.next_out=out;
        z.avail_out=capacity;
        const int status=inflate(&z,Z_NO_FLUSH);
        if(status==Z_MEM_ERROR)return State::retry;
        if(status!=Z_OK && status!=Z_STREAM_END)return State::invalid;
        const unsigned n=capacity-z.avail_out;
        if(n>expected)return State::invalid;
        if(n && !hash.consume(out,n))return State::retry;
        expected-=n;
        if(status==Z_STREAM_END)break;
    }
    if(expected)return State::invalid;
    // Allow a single unpadded stream or the game's zero fill up to 32-byte
    // alignment. Padding can straddle two reads. Reject concatenated streams.
    const unsigned tail=z.avail_in+remaining;
    if(tail>31 || (tail && length%32))return State::invalid;
    for(unsigned j=0;j<z.avail_in;++j)if(z.next_in[j])return State::invalid;
    if(remaining && !read(block,remaining))return State::retry;
    for(unsigned j=0;j<remaining;++j)if(block[j])return State::invalid;
    return hash.matches(ref.digest)?State::valid:State::invalid;
}
}
