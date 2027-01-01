// In-memory checks only. No DNS, WinHTTP session or game process.
static void bridgeIngress(){
    using namespace NexoLan::Ice;
    namespace B=Bridge;
    B::Introductions work;
    for(unsigned n=0;n<6;++n)assert(work.accept("slow",0xfffffff0u));
    assert(!work.accept("slow",0xfffffff1u));
    for(int i=1;i<=17;++i)for(int j=0;j<2;++j)
        assert(work.accept("peer"+std::to_string(i),0xfffffff2u));
    assert(work.accept("slow",200) && !work.accept("",200));
    assert(!work.accept(std::string(49,'x'),200));
    // Normal mixed-destination frame from a host plus a broadcast greeting.
    // A guest keeps only its authenticated path's routing label, even when
    // the service rotates the sender uid. The next layer still decrypts.
    Byte room[12]={1};
    Secret root{1},a{2},b{3};
    B::Lobby lobby;
    B::Peer first,second,guest;
    B::Token proof{6};
    lobby.owner.pipe=std::make_shared<B::Pipe>();
    auto &server=*lobby.owner.pipe;
    server.online=true;
    assert(first.accept(lobby,a,"one",proof) && second.accept(lobby,b,"two",proof));
    assert(guest.guest(room,root,a,{4}));
    auto &client=*guest.pipe;
    assert(client.guestTag==first.keys.tag && server.guestTag==B::zero);
    guest.proof=proof;
    assert(first.send(B::Confirm) && second.send(B::Confirm));
    Byte payload[]={1,2,3};
    assert(first.send(B::Record,payload,sizeof payload));
    std::string wire;
    assert(server.batch(wire) && wire.rfind(std::string("\"")+NexoVersion::bridgeTag,0)==0);
    // Replay the same intact opaque body under the previous frame family.
    auto oldWire=wire;
    oldWire.replace(1,sizeof NexoVersion::bridgeTag-1,"NX4.");
    client.consume("{\"uid\":\"old\",\"message\":"+oldWire+"}");
    assert(client.in.empty() && client.hello.empty() && !client.incoming);
    client.consume("{\"uid\":\"u1\",\"uid\":\"u2\",\"message\":"+wire+"}");
    client.consume("{\"uid\":\"u1\",\"message\":"+wire+",\"message\":"+wire+"}");
    auto malformed=wire;
    malformed[10]='=';
    client.consume("{\"uid\":\"u1\",\"message\":"+malformed+"}");
    assert(client.in.empty() && !client.incoming);
    client.consume("{\"uid\":\"rotated\",\"message\":"+wire+"}");
    assert(client.in.size()==2 && client.hello.empty());
    unsigned delivered=0;
    B::Message m;
    while(client.take(false,m)){
        guest.read(m,[&](Byte k,const Byte *p,unsigned size){
            assert(k==B::Record && size==sizeof payload && !std::memcmp(p,payload,size));
            ++delivered;
        });
    }
    assert(guest.ready && guest.uid=="rotated" && delivered==1 && client.incoming==0);

    // Queue sizing is exercised separately from authentication. Fixtures
    // represent ciphertext lengths and routing headers, never credentials.
    auto envelope=[](size_t n,Byte label){
        B::Bytes msg(2+n);
        msg[0]=Byte(n>>8);msg[1]=Byte(n);msg[2]=label;
        return msg;
    };
    auto record=envelope(B::overhead+B::head,1);
    const auto intro=envelope(B::greetingBytes,0);
    const auto large=envelope(B::overhead+B::head+maxWire,1);
    client.receive("other",intro.data(),intro.size());
    assert(client.hello.empty());
    record.push_back(0);
    server.receive("partial",record.data(),record.size());
    assert(server.in.empty() && !server.incoming);
    record.pop_back();
    B::Bytes full;
    for(unsigned i=0;i<256;++i)full.insert(full.end(),record.begin(),record.end());
    for(unsigned i=0;i<4;++i)server.receive("one",full.data(),full.size());
    assert(server.in.size()==3*B::recordLimit/4);
    for(unsigned i=0;i<18;++i){
        auto sender="p"+std::to_string(i);
        server.receive(sender,record.data(),record.size());
        for(unsigned j=0;j<3;++j)server.receive(sender,intro.data(),intro.size());
        assert(server.in.back().uid==sender);
    }
    assert(server.hello.size()==36 && server.in.size()==3*B::recordLimit/4+18);
    assert(server.incoming==server.hello.size()*B::greetingBytes+server.in.size()*(record.size()-2));
    // Expired work frees the same sender immediately, without a cooldown.
    for(auto &q:server.hello)q.time-=B::receiveAge;
    for(auto &q:server.in)q.time-=B::receiveAge;
    server.receive("p0",intro.data(),intro.size());
    assert(server.in.empty() && server.hello.size()==1 && server.incoming==B::greetingBytes);
    for(unsigned i=0;i<40;++i)server.receive("one",large.data(),large.size());
    assert(server.incoming<=8*B::maxBatch+B::greetingBytes);
    server.receive("two",large.data(),large.size());
    assert(server.in.back().uid=="two");
    for(unsigned i=0;i<20;++i)server.receive("c"+std::to_string(i),large.data(),large.size());
    server.receive("new",intro.data(),intro.size());
    assert(server.incoming<=B::receiveBytes && server.hello.back().uid=="new");
    assert(first.send(B::Pulse));
    server.resetQueues();
    assert(!server.incoming && !server.outgoing && server.in.empty() &&
           server.hello.empty() && server.out.empty());

    // A complete next text message must survive an over-limit frame, a
    // binary frame and ordinary fragmentation, without any real socket.
    B::Frame frame;
    unsigned messages=0;
    auto feed=[&](WINHTTP_WEB_SOCKET_BUFFER_TYPE type,const std::string &part){
        WINHTTP_WEB_SOCKET_STATUS status{};
        status.eBufferType=type;status.dwBytesTransferred=DWORD(part.size());
        assert(frame.append(status,part.data(),part.size(),[&](const std::string &text){
            assert(text=="complete");++messages;
        }));
        assert(frame.text.size()<=B::maxText);
    };
    feed(WINHTTP_WEB_SOCKET_UTF8_FRAGMENT_BUFFER_TYPE,std::string(B::maxText,'a'));
    feed(WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE,"b");
    feed(WINHTTP_WEB_SOCKET_BINARY_FRAGMENT_BUFFER_TYPE,"c");
    feed(WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE,"d");
    feed(WINHTTP_WEB_SOCKET_UTF8_FRAGMENT_BUFFER_TYPE,"comp");
    feed(WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE,"lete");
    assert(messages==1 && frame.text.empty() && !frame.discard);
    std::puts("PASS bridge framing, guest routing, bounded admission, queue fairness and reconnect cleanup");
}
