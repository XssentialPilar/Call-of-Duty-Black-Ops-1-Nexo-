// The service is an untrusted byte transport, not a lobby or an identity
// provider. The normal J-PAKE/DTLS exchange is mandatory over either path.
namespace Bridge {
enum Kind : Byte { Challenge=1, Confirm=2, Pulse=3, Record=4, Probe=5, Hint=6, Signal=7 };
constexpr unsigned probeSize=head+28;

bool derive(const Secret &key,const char *purpose,Secret &out){
    char domain[64]{};
    int n=std::snprintf(domain,sizeof domain,"NEXO-BRIDGE-%s-%s-%s",NexoVersion::text,zombies?"ZM":"MP",purpose);
    return n>0 && n<int(sizeof domain) && hash(key,reinterpret_cast<const Byte*>(domain),n,out);
}
bool seal(Pipe &pipe,const std::string &to,Secret &key,const Token &tag,Byte *plain,unsigned n){
    if(!pipe.online || !n || n>maxWire+head)return false;
    Bytes box(overhead+n);
    std::memcpy(box.data(),tag.data(),tag.size());
    return response(true,key,box.data()+tagSize,plain,n) && pipe.queue(to,std::move(box));
}
bool decrypt(Message &m,Secret &key,const Token &tag,Byte *plain,unsigned n){
    return m.body.size()==overhead+n && !std::memcmp(m.body.data(),tag.data(),tagSize) &&
           response(false,key,m.body.data()+tagSize,plain,n);
}

// Only the owner cancels the connection. Host-side peers on the same bus
// survive changing the invitation, and never share a sequence or a key.
struct Owner {
    std::shared_ptr<Pipe> pipe;
    ~Owner(){close();}
    void close(){if(pipe)pipe->cancel();pipe.reset();}
    void open(const Byte *id,const Token &to=zero){close();pipe=Pipe::open(id,to);}
};
struct Keys {
    Secret tx{},rx{};
    Token tag{};
    ~Keys(){SecureZeroMemory(this,sizeof *this);}
    bool setup(const Secret &binding,bool hostSide){
        Secret key{};Wipe wipe{key.data(),key.size()};
        if(!derive(binding,"tag",key) || !derive(binding,"host",hostSide?tx:rx) ||
           !derive(binding,"guest",hostSide?rx:tx))return false;
        std::memcpy(tag.data(),key.data(),tag.size());
        return tag!=zero;
    }
};

// An encrypted request is not a reservation. The host first checks that
// this sender can receive and return a fresh, per-invitation cookie.
// Limit decrypt/verify work separately from authenticated records. Keep
// enough room for all 17 guests to send both steps in the same frame.
// A service UID is a short-lived scheduling hint, never an identity.
struct Introductions {
    struct Row {
        char uid[49]{};
        uint32_t last=0;
        NexoLan::Ingress::Bucket<6,6> quota;
    };
    std::array<Row,64> rows{};
    NexoLan::Ingress::Bucket<96,64> total;
    bool accept(const std::string &uid,uint32_t now){
        if(uid.empty() || uid.size()>48 || !total.has(now))return false;
        Row *candidate=nullptr;
        for(auto &row:rows){
            if(row.uid[0] && uid==row.uid){candidate=&row;break;}
            if(!candidate && (!row.uid[0] || now-row.last>=1000u))candidate=&row;
        }
        if(!candidate)return false;
        if(uid!=candidate->uid){
            *candidate={};
            std::memcpy(candidate->uid,uid.data(),uid.size());
        }
        if(!candidate->quota.take(now))return false;
        candidate->last=now;
        return total.take(now);
    }
};
struct Lobby {
    Introductions budget;
    Owner owner;
    Byte id[12]{};
    Secret hello{},cookieKey{};
    unsigned epoch=0;
    ~Lobby(){clear();}
    void clear(){
        budget={};
        SecureZeroMemory(hello.data(),hello.size());
        SecureZeroMemory(cookieKey.data(),cookieKey.size());
    }
    void close(){owner.close();clear();epoch=0;SecureZeroMemory(id,sizeof id);}
    bool issue(const Secret &root){
        clear();
        if(!derive(root,"knock",hello) || !randomBytes(cookieKey.data(),32))return false;
        ++epoch;return true;
    }
    bool cookie(const Token &nonce,const std::string &uid,uint32_t bucket,Token &out){
        if(uid.empty() || uid.size()>48)return false;
        Byte info[68]{};
        std::memcpy(info,nonce.data(),16);
        putRoomInt(info+16,bucket);
        std::memcpy(info+20,uid.data(),uid.size());
        Secret mac{};Wipe wipe{mac.data(),mac.size()};
        if(!hash(cookieKey,info,unsigned(20+uid.size()),mac))return false;
        std::memcpy(out.data(),mac.data(),16);
        return out!=zero;
    }
    bool request(Message &m,Token &nonce,Token &proof){
        Byte plain[32]{};Wipe wipe{plain,sizeof plain};
        if(!owner.pipe || m.body.size()!=greetingBytes || !budget.accept(m.uid,GetTickCount()) ||
           !decrypt(m,hello,zero,plain,sizeof plain))return false;
        std::memcpy(nonce.data(),plain,16);std::memcpy(proof.data(),plain+16,16);
        return nonce!=zero;
    }
    bool verify(const Token &nonce,const std::string &uid,const Token &proof,const Secret &binding){
        auto bucket=uint32_t(GetTickCount64()/12000);
        Token current{},old{};
        if(!cookie(nonce,uid,bucket,current))return false;
        if(proof!=zero && (proof==current ||
           (cookie(nonce,uid,bucket-1,old) && proof==old)))return true;
        Keys keys;
        if(keys.setup(binding,true)){
            Byte plain[head]={Challenge};Wipe erase{plain,sizeof plain};
            std::memcpy(plain+6,current.data(),16);
            seal(*owner.pipe,uid,keys.tx,keys.tag,plain,head);
        }
        return false;
    }
};

struct Peer {
    Owner owner; // only guests own their pipe
    std::shared_ptr<Pipe> pipe;
    Keys keys;
    Secret hello{};
    Token nonce{},proof{};
    std::string uid;
    unsigned generation=0;
    uint32_t seq=0,seen=0,probeSeq=0,probeSeen=0;
    uint64_t due=0,last=0,probeDue=0,heard=0;
    bool lost=false;
    unsigned recovery=0;
    bool ready=false,hostSide=false,remoteNeedsBridge=false,direct=false;
    ~Peer(){
        SecureZeroMemory(hello.data(),hello.size());
        SecureZeroMemory(proof.data(),proof.size());
        SecureZeroMemory(nonce.data(),nonce.size());
    }
    bool guest(const Byte *id,const Secret &root,const Secret &binding,const Token &random){
        nonce=random;
        if(!keys.setup(binding,false) || !derive(root,"knock",hello))return false;
        owner.open(id,keys.tag);pipe=owner.pipe;
        return bool(pipe);
    }
    bool accept(Lobby &lobby,const Secret &binding,const std::string &target,const Token &answer){
        if(!keys.setup(binding,true))return false;
        pipe=lobby.owner.pipe;proof=answer;uid=target;
        hostSide=true;ready=true;last=GetTickCount64();
        generation=pipe->generation;
        return true;
    }
    bool send(Kind kind,const Byte *data=nullptr,unsigned size=0,bool broadcast=false){
        if(!ready || !pipe || !pipe->online || seq==UINT32_MAX || size>maxWire || (size && !data))return false;
        Bytes plain(head+size);
        Wipe wipe{plain.data(),plain.size()};
        plain[0]=kind;plain[1]=Byte(!direct);
        putRoomInt(plain.data()+2,++seq);
        std::memcpy(plain.data()+6,proof.data(),16);
        if(size)std::memcpy(plain.data()+head,data,size);
        return seal(*pipe,broadcast?std::string{}:uid,keys.tx,keys.tag,plain.data(),unsigned(plain.size()));
    }
    // ICE may continue reporting "connected" for a while after a router
    // has dropped its mapping. Probes are distinct from game data, use a
    // separate sequence, and cannot be echoed back by the relay.
    bool probe(Byte *wire){
        if(probeSeq==UINT32_MAX)return false;
        Byte plain[head]={Probe};Wipe erase{plain,sizeof plain};
        putRoomInt(plain+2,++probeSeq);
        std::memcpy(plain+6,proof.data(),16);
        return response(true,keys.tx,wire,plain,head);
    }
    void hear(Byte *wire,uint64_t now){
        Byte plain[head]{};Wipe erase{plain,sizeof plain};
        if(!response(false,keys.rx,wire,plain,head) || plain[0]!=Probe ||
           std::memcmp(plain+6,proof.data(),16))return;
        auto number=getRoomInt(plain+2);
        if(number>probeSeen){
            if(lost){
                recovery=(now-heard<=650)?recovery+1:1;
                if(recovery>=2){lost=false;recovery=0;}
            }
            probeSeen=number;heard=now;
        }
    }
    // Give three probes a chance to arrive. Require a second authenticated
    // packet on recovery so one late datagram cannot switch the route back.
    bool healthy(uint64_t now){
        if(!heard)heard=now;
        if(now-heard>=1050){lost=true;recovery=0;}
        return !lost;
    }
    void tick(bool udp){
        if(!pipe->online)return;
        const auto now=GetTickCount64();
        bool changed=generation!=pipe->generation;
        if(udp!=direct || changed)due=0;
        direct=udp;generation=pipe->generation;
        if(now<due)return;
        if(!ready){
            Byte request[32]{};
            Wipe wipe{request,sizeof request};
            std::memcpy(request,nonce.data(),16);
            std::memcpy(request+16,proof.data(),16);
            seal(*pipe,{},hello,zero,request,sizeof request);
            due=now+950;
        }else{
            // A reconnect assigns a fresh service uid. Recover it only from
            // authenticated traffic, even if both connections were replaced.
            send(Pulse,nullptr,0,changed || now-last>3600);
            due=now+2000;
        }
    }
    bool wantsRelay(bool udp)const{
        return ready && (!udp || (pipe->online && (!direct || remoteNeedsBridge) && GetTickCount64()-last<5000));
    }
    bool matches(const Message &m)const{
        return m.body.size()>=overhead+head && !std::memcmp(m.body.data(),keys.tag.data(),tagSize);
    }
    template<class Deliver>
    void read(Message &m,Deliver deliver){
        if(!matches(m) || m.body.size()>overhead+head+maxWire)return;
        Bytes plain(m.body.size()-overhead);
        Wipe wipe{plain.data(),plain.size()};
        if(!decrypt(m,keys.rx,keys.tag,plain.data(),unsigned(plain.size())))return;
        const unsigned n=unsigned(plain.size()-head);
        const auto kind=plain[0];
        if(plain[1]>1 || (kind==Hint?n!=6:kind==Signal?n!=Paths::wireSize:(kind==Record)!=(n!=0)))return;
        auto number=getRoomInt(plain.data()+2);
        Token ticket{};std::memcpy(ticket.data(),plain.data()+6,16);
        if(kind==Challenge && !hostSide && !ready && !number && ticket!=zero){
            proof=ticket;due=0;return;
        }
        if(number<=seen || proof==zero || proof!=ticket)return;
        if(kind==Confirm && !hostSide){
            ready=true;SecureZeroMemory(hello.data(),hello.size());
        }else if(!ready || (kind!=Pulse && kind!=Record && kind!=Signal && !(hostSide && kind==Hint)))return;
        seen=number;last=GetTickCount64();
        if(uid!=m.uid){uid=m.uid;due=0;}
        remoteNeedsBridge=plain[1]!=0;
        if(kind==Record || kind==Hint || kind==Signal)deliver(kind,plain.data()+head,n);
    }
};
}
