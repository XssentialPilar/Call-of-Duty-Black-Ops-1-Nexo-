// Alternative packaging of the same PC game assets. Never extract or write
// archive contents. Validate both ZIP directories against T5's reader, then
// compare the complete logical archive to an offline reference.
namespace ContentIwd {
struct Reference {
    std::string_view path;
    unsigned count,total,largest;
    Byte digest[32];
};
#include "iwd_catalog.h"

static constexpr const Reference *reference(size_t i){
    for(const auto &r:catalog)if(r.path==NexoContent::files[i].path)return &r;
    return nullptr;
}
static_assert([]{
    for(size_t i=0;i<std::size(NexoContent::files);++i){
        const auto &f=NexoContent::files[i];
        if(!f.map && (!reference(i) || reference(i)->total>320u*1024*1024))return false;
    }
    return true;
}());
static constexpr unsigned maxBytes(size_t i){
    const auto *r=reference(i);
    return r ? r->total+r->total/16+4u*1024*1024 : 0;
}
static unsigned u16(const Byte *p){return unsigned(p[0])|(unsigned(p[1])<<8);}
static unsigned u32(const Byte *p){return u16(p)|(u16(p+2)<<16);}
struct Entry {
    std::string name;
    unsigned at,flags,method,crc,packed,bytes;
    const Byte *original;
    Byte digest[32]{};
};
struct Reader {
    HANDLE file;
    Byte *buf;
    bool get(unsigned at,Byte *dst,unsigned n)const{
        LARGE_INTEGER offset{};
        offset.QuadPart=at;
        DWORD got=0;
        return !quit.load() && SetFilePointerEx(file,offset,nullptr,FILE_BEGIN)
            && ReadFile(file,dst,n,&got,nullptr) && got==n;
    }

    State payload(Entry &e,unsigned offset)const{
        Hash hash;
        if(!hash.start())return State::retry;
        constexpr unsigned chunk=128*1024;
        unsigned crc=0,left=e.bytes,input=e.packed;
        z_stream stream{};
        if(e.method && inflateInit2(&stream,-MAX_WBITS)!=Z_OK)return State::retry;
        struct End {
            z_stream &z;
            ~End(){if(z.state)inflateEnd(&z);}
        } end{stream};
        for(;;){
            if(quit.load())return State::retry;
            if(!stream.avail_in && input){
                const auto n=std::min(chunk,input);
                if(!get(offset,buf,n))return State::retry;
                stream.next_in=buf;
                stream.avail_in=n;
                offset+=n;
                input-=n;
            }
            Byte *out=buf;
            unsigned produced=stream.avail_in;
            bool done=!input;
            if(e.method){
                out+=chunk;
                const unsigned space=std::min(chunk,left+1);
                stream.next_out=out;
                stream.avail_out=space;
                const int status=inflate(&stream,Z_NO_FLUSH);
                if(status==Z_MEM_ERROR)return State::retry;
                if(status!=Z_OK && status!=Z_STREAM_END)return State::invalid;
                produced=space-stream.avail_out;
                done=status==Z_STREAM_END;
            }else stream.avail_in=0;
            if(produced>left)return State::invalid;
            if(produced && !hash.consume(out,produced))return State::retry;
            crc=crc32(crc,out,produced);
            left-=produced;
            if(done)break;
        }
        if(input || stream.avail_in || left || crc!=e.crc)return State::invalid;
        return BCryptFinishHash(hash.hash,e.digest,sizeof e.digest,0)>=0 ? State::valid:State::retry;
    }
};

static State verify(HANDLE file,size_t index,unsigned length,Byte *block){
    const auto *ref=reference(index);
    if(!ref || length<22 || length>maxBytes(index))return State::invalid;
    Reader reader{file,block};
    const unsigned tail=std::min(length,65535u);
    if(!reader.get(length-tail,block,tail))return State::retry;
    unsigned pos=tail-22;
    while(u32(block+pos)!=0x06054b50u){
        if(!pos)return State::invalid;
        --pos;
    }
    const Byte *footer=block+pos;
    const unsigned count=u16(footer+10),size=u32(footer+12),start=u32(footer+16);
    if(pos+22+u16(footer+20)!=tail || u32(footer+4) || u16(footer+8)!=count ||
       count<ref->count || count>ref->count+512 || size>2u*1024*1024 || size<count*46 ||
       uint64_t(start)+size!=uint64_t(length-tail)+pos)return State::invalid;
    std::vector<Byte> central(size);
    if(!reader.get(start,central.data(),size))return State::retry;
    std::vector<Entry> entries;
    unsigned total=0;
    pos=0;
    for(unsigned n=0;n<count;++n){
        if(size-pos<46)return State::invalid;
        const auto *c=central.data()+pos;
        const unsigned len=u16(c+28);
        pos+=46+len+u16(c+30)+u16(c+32);
        if(pos>size || u32(c)!=0x02014b50u || u16(c+34) || !len || len>=256)return State::invalid;
        Entry e{std::string(reinterpret_cast<const char*>(c+46),len),u32(c+42),
                u16(c+8),u16(c+10),u32(c+16),u32(c+20),u32(c+24),c+46};
        // Only stored or raw DEFLATE. T5 seeks directly in streamable audio.
        if((e.flags&~0x80eu) || (e.method!=0 && e.method!=8) ||
           (!e.method && (e.packed!=e.bytes || (e.flags&6))) ||
           e.bytes>ref->largest || e.bytes>ref->total-total)return State::invalid;
        for(char &ch:e.name){
            if(ch<' ' || ch>'~' || ch=='\\' || ch==':')return State::invalid;
            if(ch>='A' && ch<='Z')ch+=32;
        }
        if(e.name.starts_with("sound/") && e.method)return State::invalid;
        if(e.name.back()=='/' && e.bytes)return State::invalid;
        total+=e.bytes;
        entries.push_back(std::move(e));
    }
    if(pos!=size || total!=ref->total)return State::invalid;
    // Consume in disk order. Reject overlaps, unexpected local records and
    // conflicting descriptors. Bound every read before seeking.
    std::sort(entries.begin(),entries.end(),[](auto &a,auto &b){return a.at<b.at;});
    pos=0;
    for(auto &e:entries){
        const unsigned len=unsigned(e.name.size());
        if(pos!=e.at || start-pos<30+len)return State::invalid;
        if(!reader.get(pos,block,30+len))return State::retry;
        if(u32(block)!=0x04034b50u || u16(block+6)!=e.flags || u16(block+8)!=e.method ||
           u16(block+26)!=len || memcmp(block+30,e.original,len))return State::invalid;
        if(!(e.flags&8) && (u32(block+14)!=e.crc || u32(block+18)!=e.packed ||
                             u32(block+22)!=e.bytes))return State::invalid;
        pos+=30+len+u16(block+28);
        if(pos>start || e.packed>start-pos)return State::invalid;
        const State result=reader.payload(e,pos);
        if(result!=State::valid)return result;
        pos+=e.packed;
        if(e.flags&8){
            if(start-pos<12)return State::invalid;
            if(!reader.get(pos,block,std::min(start-pos,16u)))return State::retry;
            const unsigned skip=u32(block)==0x08074b50?4:0;
            const Byte *d=block+skip;
            if(start-pos<12+skip || u32(d)!=e.crc || u32(d+4)!=e.packed || u32(d+8)!=e.bytes)
                return State::invalid;
            pos+=12+skip;
        }
    }
    if(pos!=start)return State::invalid;
    std::sort(entries.begin(),entries.end(),[](auto &a,auto &b){return a.name<b.name;});
    Hash catalogHash;
    if(!catalogHash.start())return State::retry;
    unsigned files=0;
    for(size_t n=0;n<entries.size();++n){
        auto &e=entries[n];
        if(n && entries[n-1].name==e.name)return State::invalid;
        // Some ZIP writers include explicit parent directories.
        if(e.name.back()=='/'){
            if(n+1==entries.size() || !entries[n+1].name.starts_with(e.name))return State::invalid;
            continue;
        }
        ++files;
        unsigned len=unsigned(e.name.size());
        if(!catalogHash.consume(reinterpret_cast<Byte*>(&len),4) ||
           !catalogHash.consume(reinterpret_cast<Byte*>(e.name.data()),len) ||
           !catalogHash.consume(reinterpret_cast<Byte*>(&e.bytes),4) ||
           !catalogHash.consume(e.digest,32))return State::retry;
    }
    return files==ref->count && catalogHash.matches(ref->digest)?State::valid:State::invalid;
}
}
