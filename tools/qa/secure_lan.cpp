// Standalone Win32 transport fixture. Link with bo1_lan.cpp and bo1_dtls.cpp.
// Include the secure transport once here for the private PBKDF2 test seam.
namespace NexoLan {
static bool ownsChannel=false;
bool gameTransportOwned() { return ownsChannel; }
}
#include "bo1_secure.cpp"
#include <chrono>
#include <timeapi.h>
#pragma comment(lib,"winmm.lib")
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <set>
#include <string>
#include <thread>
#include <vector>
#ifdef NEXO_FILTER_TEST
namespace NexoLan::Ice {bool testRouterLease();bool testBridgePackets();bool testUsingAlternate(Endpoint,bool);}
namespace NexoLan::Ice {void testTrace(); unsigned testIncoming(); unsigned testAgents(); void testDrainWorkers();}
#endif

SOCKET ip_socket=INVALID_SOCKET;
namespace qa {
using namespace NexoLan;
using Clock=std::chrono::steady_clock;
constexpr size_t payloadSize=1264;
constexpr unsigned normalEchoCount=48;

#ifdef NEXO_FILTER_TEST
// Unlike the request/reply checks, frames in this stream are NEVER retried.
// Exercise a moving game with 30, 60 and 120 updates/sec, including two
// downstream outages while authenticated lobby traffic remains active.
struct GameStream {
    static constexpr unsigned base=0x100000, count=540;
    unsigned sent=0,web=0,other=0;
    std::set<unsigned> seen;
    Clock::time_point begin{},last{},cycle{};
    long long maxGap=0;
    long long elapsed()const{
        return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-begin).count();
    }
    bool block()const{
        if(!sent)return false;
        const auto ms=elapsed();
        return (ms>=1500 && ms<2200) || (ms>=5200 && ms<5900);
    }
    template<class F> bool run(F transmit){
        if(!sent)begin=Clock::now();
        auto ms=elapsed();
        const auto now=Clock::now();
        if(sent && ms<9500 && now-cycle>std::chrono::milliseconds(120))
            std::fprintf(stderr,"Stream source paused at %lld ms for %lld ms, sent=%u\n",
                 ms,(long long)std::chrono::duration_cast<std::chrono::milliseconds>(now-cycle).count(),sent);
        cycle=now;
        const auto due=unsigned(ms<2000?ms*30/1000:ms<6000?60+(ms-2000)*60/1000:
                                ms<8000?300+(ms-6000)*120/1000:count);
        while(sent<count && sent<=due)transmit(base+sent++);
        return ms>=9400;
    }
};
#endif

void require(bool ok,const char *what){
    if(ok)return;
    std::fprintf(stderr,"FAIL %s (%s)\n",what,secureError());
    std::exit(1);
}
#ifndef KISAK_SP
#include "playercard_transport.inl"
#endif
// Two real DTLS endpoints and in-memory datagrams only. The primary send
// callback can fail independently of the candidate used by writeProbe().
void checkPending(){
    using Packet=std::vector<unsigned char>;
    struct Pipe { std::deque<Packet> queue; bool blocked=false; } toHost,toGuest,alternate;
    auto send=[](void *context,const unsigned char *data,size_t size){
        auto &out=*static_cast<Pipe*>(context);
        if(out.blocked)return false;
        out.queue.emplace_back(data,data+size);
        return true;
    };
    Dtls guest,host;
    unsigned char key[32]{1},id[6]{2},binding[Dtls::bindingSize]{3},plain[16384]{};
    require(guest.init(false,key,id,send,&toHost,binding) &&
            host.init(true,key,id,send,&toGuest,binding),"DTLS fixture initialization");
    auto step=[&](Dtls &tls,Pipe &input){
        if(input.queue.empty())return tls.step(nullptr,0,plain,sizeof plain);
        auto packet=std::move(input.queue.front());input.queue.pop_front();
        return tls.step(packet.data(),packet.size(),plain,sizeof plain);
    };
    for(int i=0;i<100 && (!guest.ready() || !host.ready() || !toHost.queue.empty() || !toGuest.queue.empty());++i)
        require(step(guest,toGuest)==0 && step(host,toHost)==0,"DTLS loopback handshake");
    require(guest.ready() && host.ready(),"DTLS loopback ready");
    const unsigned char first=1,stale=2,probe=3,fresh=4;
    toHost.blocked=true;
    require(guest.write(&first,1),"short backpressure");
    RoomPacket optional{};
    require(!guest.writeOptional(optional.data(),optional.size()),"card skips occupied game queue");
    toHost.blocked=false;
    require(step(guest,toGuest)==0 && step(host,toHost)==1 && plain[0]==first,"retry recent packet");
    toHost.blocked=true;
    require(!guest.writeOptional(optional.data(),optional.size()),"congested card discarded");
    require(guest.write(&stale,1) && !guest.writeProbe(&probe,1,send,&alternate) &&
            alternate.queue.empty(),"pending game packet must not use probe callback");
    std::this_thread::sleep_for(std::chrono::milliseconds(550));
    require(step(guest,toGuest)==0 && guest.writeProbe(&probe,1,send,&alternate) &&
            step(host,alternate)==1 && plain[0]==probe,"stale packet must not block alternate path probe");
    toHost.blocked=false;
    require(guest.write(&fresh,1) && step(host,toHost)==1 && plain[0]==fresh &&
            toHost.queue.empty(),"no stale input replay after recovery");
    std::puts("PASS DTLS short retry, alternate probe and stale packet expiry");
#ifndef KISAK_SP
    checkCards([&](bool fromHost,RoomPacket &packet){
        Dtls &writer=fromHost?host:guest;
        Dtls &reader=fromHost?guest:host;
        auto &pipe=fromHost?toGuest:toHost;
        require(writer.writeOptional(packet.data(),packet.size()) && !pipe.queue.empty() &&
                pipe.queue.front().size()>packet.size() && Dtls::isProtected(pipe.queue.front().data(),pipe.queue.front().size()),
                "card travels in a DTLS application record");
        require(step(reader,pipe)==int(packet.size()) && !std::memcmp(packet.data(),plain,packet.size()) &&
                Cards::Protocol::control(plain,int(packet.size())),"card transfer");
        std::memcpy(packet.data(),plain,packet.size());
    });
#endif
}
struct Samples {
    unsigned count=0;
    double maxUs=0;
    template<class F> auto run(F action){
        const auto begin=Clock::now();
        const auto result=action();
        const auto duration=std::chrono::duration<double,std::micro>(Clock::now()-begin).count();
        ++count;
        maxUs=(std::max)(maxUs,duration);
        return result;
    }
};
void reference(size_t n,const Key &expected){
    auto sample=std::make_shared<Derivation>();
    sample->input.reset(new unsigned char[n]);
    std::memset(sample->input.get(),'A',n);
    sample->length=ULONG(n);
    for(int i=0;i<16;++i)sample->salt[i]=Bytes(i);
    ++deriving;
    deriveKey(nullptr,new std::shared_ptr<Derivation>(sample));
    require(sample->done.load() && sample->ok && !sample->input && sample->key==expected,
            "PBKDF2 vector");
}
void checkDerivation(){
    // Temporary vectors produced independently by Python hashlib.
#include "pbkdf2_vectors.h"
    const std::string tooLong(1024*1024+1,'A');
    require(!secureHost(tooLong.c_str()) && secureState()==SecureState::Failed,"password size limit");
    unsigned char packet[16]{};
    Endpoint fake{0xc0a80001,3074};
    require(secureReceive(fake,packet,16,16)==0 && !secureSend(fake,packet,16),"failed session closed");
    ownsChannel=true;
    secureStop();
    require(secureActive() && secureReceive(fake,packet,16,16)==0 && !secureSend(fake,packet,16),
            "LAN must not send or deliver bare game data while its channel is draining");
    ownsChannel=false;
    require(!secureActive() && secureReceive(fake,packet,16,16)==16,"ordinary UDP restored");
    std::puts("PASS LAN draining blocks clear game messages up to channel release");
    std::puts("PASS PBKDF2 1/64/65/1048576, overlength, failed session, restore");
}

void checkConfirmations(){
    const DWORD start=0xffffff00u;
    const Endpoint a{0xc0a80101u,3074},b{a.ip,a.port+1};
    Hello msg{};
    putRoomInt(msg.data()+84,start);
    msg[20]=1;
    auto *nonce=msg.data()+20;
    require(confirmations.stage(a,msg,start) && !lookup(a),"confirmation does not allocate a peer");
    require(!confirmations.find(b,nonce,start),"confirm bound to endpoint");
    ++msg[20];
    require(!confirmations.find(a,nonce,start),"confirm bound to nonce");
    --msg[20];
    require(confirmations.find(a,nonce,start+2999) && !confirmations.find(a,nonce,start+3000),
            "unclaimed confirmation expires across clock wrap");
    require(confirmations.stage(a,msg,start+3100),"delayed guest may retry");
    const auto *parked=confirmations.find(a,nonce,start+3200);
    require(parked!=nullptr,"retry with current cookie");
    confirmations.consume(a,*parked);
    require(!confirmations.find(a,nonce,start+3201) && !confirmations.stage(a,msg,start+3201),
            "spent confirmation cannot reopen negotiation");
    require(confirmations.stage(b,msg,start+3201),"same IP distinct port is independent");
    ++msg[20];
    require(confirmations.stage(a,msg,start+cookiePeriod) &&
            !confirmations.find(a,nonce,start+cookiePeriod+1),"staging does not extend cookie lifetime");
    --msg[20];
    confirmations.reset();
    require(!confirmations.find(b,nonce,start+3202),"room restart forgets confirmation");
    for(unsigned i=1;i<=96;++i)
        require(confirmations.stage({a.ip,i},msg,start),"confirmation capacity");
    require(!confirmations.stage({a.ip,97},msg,start) && confirmations.find({a.ip,1},nonce,start),
            "bounded staging preserves oldest guest");
    require(confirmations.stage({a.ip,97},msg,start+3000),"staging capacity recovered");
    confirmations.reset();
    const Endpoint recycled{Ice::host.ip+1,Ice::host.port};
    require(!confirmations.stage(recycled,msg,start) &&
            confirmations.stage(recycled,msg,start,41) &&
            confirmations.find(recycled,nonce,start,41) &&
            !confirmations.find(recycled,nonce,start,42),"confirmation tied to ICE route generation");
    confirmations.reset();
    server=true;
    auto old=std::make_shared<Peer>();
    old->remote=recycled;
    old->generation=41;
    old->created=start;
    old->busy=true;
    auto slot=old;
    progress(slot,start);
    require(!slot && old.use_count()==1 && old->busy,"stale ICE worker can only finish its own object");
    old->busy=false;
    old->nOut=1;
    slot=old;
    progress(slot,start);
    require(!slot && old->nOut==1,"never flush a retired route's pending flight");
    server=false;
    std::puts("PASS bounded confirmation staging, expiry, replay, session reset and retry");
}

bool pairIce(bool hostRole,bool stun,bool deny){
    char in[Ice::maxCode]{},out[Ice::maxCode]{};
    auto read=[&]{
        require(!!std::fgets(in,sizeof in,stdin),"signalling pipe");
        in[std::strcspn(in,"\r\n")]=0;
    };
    auto wait=[&]{
        auto since=GetTickCount();
        while(Ice::phase()==Ice::Phase::Gathering && GetTickCount()-since<30000)Sleep(2);
    };
    auto output=[&]{
        char saved[Ice::maxCode]{};
        require(Ice::exportCode(saved) && Ice::exportCode(out) && !std::strcmp(saved,out) &&
                !std::strcmp(Ice::visibleCode(),out),"same displayed and copied code");
        SecureZeroMemory(saved,sizeof saved);
        std::puts(out);std::fflush(stdout);
    };
    char original[Ice::maxCode]{};
    if(hostRole){read();strcpy_s(original,in);}
    require(Ice::begin(hostRole,stun,hostRole?in:nullptr),"prepare pass or accept it");
    wait();
    if(!hostRole){
        require(Ice::phase()==Ice::Phase::Pass,"guest key");
        output();read();
        char wrong[Ice::maxCode]{};
        strcpy_s(wrong,in);
        auto *mode=wrong+sizeof(NexoVersion::scheme)-1;
        std::memcpy(mode,zombies?"mp":"zm",2);
        require(!Ice::connect(wrong) && Ice::phase()==Ice::Phase::Pass,"wrong game does not count");
        // A valid envelope for a different recipient, not a damaged GCM record.
        require(Ice::testOtherRecipient(in,wrong),"distinct recipient fixture");
        require(!Ice::connect(wrong) && Ice::phase()==Ice::Phase::Pass,"wrong recipient does not count");
        if(stun || deny){
            char *c=in+std::strlen(in)-8;
            *c=*c=='A'?'B':'A';
            require(!Ice::connect(in) && Ice::phase()==Ice::Phase::Receipt,"damaged link");
            output();Ice::receiptSent();read();
            if(deny){
                c=in+std::strlen(in)-9;
                *c=*c=='A'?'B':'A';
                require(!Ice::connect(in) && Ice::phase()==Ice::Phase::Receipt,"second damaged link");
                output();Ice::receiptSent();
                require(Ice::phase()==Ice::Phase::Blocked && !Ice::connect(in),"guest block");
                return false;
            }
        }
        require(!Ice::importCode(false,false,"nexo-bo1-1.4.2-s2://mp/join/a nexo-bo1-1.4.2-s2://mp/join/b") &&
                Ice::phase()==Ice::Phase::Pass,"reject multiple codes without charging a retry");
        const std::string wrapped=" <"+std::string(in,80)+"\r\n"+std::string(in+80)+"> ";
        require(Ice::importCode(false,false,wrapped.c_str()),"decrypt wrapped host invitation");
        wait();
        output();
        require(Ice::connect(),"start guest");
    }else{
        output();
        require(Ice::seconds()>0 && Ice::seconds()<=60,"initial lease");
        read();
        if(stun || deny){
            require(Ice::connect(in) && Ice::attempt()==2 && Ice::seconds()>110,"one authenticated correction");
            require(!Ice::connect(in),"retry receipt consumed");
            output();read();
            if(deny){
                require(Ice::connect(in) && Ice::phase()==Ice::Phase::Blocked,"host block");
                Ice::cancel();
                require(!Ice::begin(true,false,original),"blocked key remains blocked after cancel");
                Ice::reset();
                require(Ice::begin(true,false,original),"different lobby allowed");
                return false;
            }
        }
        require(!Ice::connect(out),"reject offer as answer");
        char saved=in[30];in[30]=saved=='A'?'B':'A';
        require(!Ice::connect(in),"reject mismatched answer");
        in[30]=saved;
        require(Ice::importCode(true,false,in),"accept once");
        require(!Ice::visibleCode(),"consumed link no longer visible");
        require(!Ice::connect(in),"one use");
    }
    DWORD now=GetTickCount();
    SecureZeroMemory(in,sizeof in);SecureZeroMemory(out,sizeof out);
    while(Ice::phase()==Ice::Phase::Checking && GetTickCount()-now<12000)Sleep(2);
    require(Ice::keep() && Ice::active(),"ICE direct connection");
    if(hostRole)require(!Ice::begin(true,false,original),"accepted key cannot join twice");
    return true;
}
#ifdef NEXO_FILTER_TEST
// The loopback fixture sends all probes to a socket that never replies.
void blockedRoom(){
    WSADATA wsa{};
    require(!WSAStartup(MAKEWORD(2,2),&wsa),"Winsock");
    require(Ice::createRoom(false),"prepare test invitation");
    DWORD begin=GetTickCount();
    while(!Ice::roomCode() && GetTickCount()-begin<8000)Sleep(5);
    require(Ice::roomCode()!=nullptr,"test invitation");
    char invitation[Ice::maxCode]{};
    strcpy_s(invitation,Ice::roomCode());
    Ice::reset();
    Ice::JoinClock clock;
    clock.start(GetTickCount());
    require(Ice::joinRoom(invitation,false),"begin blocked connection");
    SecureZeroMemory(invitation,sizeof invitation);
    DWORD last=clock.origin;
    for(;;){
        const auto now=GetTickCount();
        const auto phase=Ice::phase();
        require(!Ice::active() && !Ice::count() && !secureActive() &&
                (phase==Ice::Phase::Checking || phase==Ice::Phase::Failed),"no admission without a reply");
        const bool elapsed=!clock.remaining(now);
        if(elapsed && !clock.retry(now))break;
        if(elapsed || (phase==Ice::Phase::Failed && now-last>=1000)){
            require(Ice::retryRoomRoute(clock.remaining(now)),"refresh blocked route");
            last=now;
        }
        Sleep(10);
    }
    Ice::reset();
    auto ms=GetTickCount()-clock.origin;
    require(clock.retrying && ms>=Ice::roomJoinMaxMs && ms<Ice::roomJoinMaxMs+2000 &&
            !Ice::sharedGuest() && Ice::phase()==Ice::Phase::Idle,"single retry and clean exit");
    std::printf("PASS no guest admitted during blocked 30+90 second attempt (%lu ms)\n",ms);
    Ice::testDrainWorkers();
    WSACleanup();
}
#endif
void clipboardCases(const char *line,char (&out)[Ice::maxCode]){
    std::wstring link;
    for(auto p=line;*p && *p!='\r' && *p!='\n';++p)link+=wchar_t(*p);
    auto read=[&](const std::wstring &text){
        return Ice::testClipboard(text.c_str(),text.size()+1,out);
    };
    const auto suffix=link.substr(sizeof(NexoVersion::scheme)-1);
    for(auto prefix:{L"nexo://",L"nexo-bo1-1.3.12://",L"nexo-bo1-1.4.0://",L"nexo-bo1-1.4.1://",L"nexo-bo1-1.4.3://"}){
        const auto foreign=prefix+suffix;
        require(!read(foreign) && Ice::linkIssue()==Ice::LinkIssue::Version,"different release in clipboard");
    }
    require(!read(link+L"\n"+link) && Ice::linkIssue()==Ice::LinkIssue::Multiple,"multiple links");
    require(!read(L"https://example.test/?url="+link),"web wrapper");
    require(!read(L"arbitrary text: "+link),"ambiguous text");
    require(!read(L"\u202e"+link),"direction override");
    require(!read(link+L"\u2603"),"foreign payload character");
    require(!Ice::testClipboard(link.c_str(),link.size(),out),"bounded unterminated input");
    require(read(L"\u200e<"+link+L">\r\n"),"wrapped link");
    require(read(L"22/12/26, 10:25 - Test: "+link),"timestamp without brackets");
    require(read(L"[10:25\u202fam, 22/12/2026] Jos\u00e9: \u2066"+link.substr(0,37)+
                 L"\u200b\r\n"+link.substr(37)+L"\u2069\u200e"),"chat formatting");
    require(std::strlen(out)==link.size() && !std::memcmp(out,line,link.size()),"preserve complete URL");
}
DWORD shareRoom(bool hostRole,bool stun,unsigned waitMs,bool reverse,bool simultaneous){
    DWORD pasted=0;
    char code[Ice::maxCode]{};
    if(reverse){
        if(hostRole){
            require(Ice::createRoom(stun),"host the match behind a closed inbound path");
            if(simultaneous){
                DWORD since=GetTickCount();
                while(!Ice::roomCode() && GetTickCount()-since<12000)Sleep(2);
                require(Ice::roomCode()!=nullptr,"initial invitation");
                std::puts(Ice::roomCode());std::fflush(stdout);
            }
            require(std::fgets(code,sizeof code,stdin)!=nullptr,"read guest link");
            char clean[Ice::maxCode]{};
            clipboardCases(code,clean);
            require(!Ice::contactGuest(clean,0) && Ice::linkIssue()==Ice::LinkIssue::Capacity,"no capacity");
            require(!Ice::contactGuest(zombies?"nexo-bo1-1.4.2-s2://mp/guest/abc":"nexo-bo1-1.4.2-s2://zm/guest/abc",1) &&
                    Ice::linkIssue()==Ice::LinkIssue::WrongMode,"wrong game mode");
            require(!Ice::contactGuest(zombies?"nexo-bo1-1.4.2-s2://zm/room/abc":"nexo-bo1-1.4.2-s2://mp/room/abc",1) &&
                    Ice::linkIssue()==Ice::LinkIssue::NeedGuest,"wrong link direction");
            auto tail=std::strlen(clean)-7;
            const char saved=clean[tail];clean[tail]=saved=='a'?'b':'a';
            require(!Ice::contactGuest(clean,1) && Ice::linkIssue()==Ice::LinkIssue::Invalid,"damaged link");
            clean[tail]=saved;
            require(Ice::contactGuest(clean,seats-1) && Ice::linkIssue()==Ice::LinkIssue::None,"connect out to guest");
            require(!Ice::contactGuest(clean,seats-1) && Ice::linkIssue()==Ice::LinkIssue::Busy,"avoid duplicate route");
            SecureZeroMemory(clean,sizeof clean);
        }else{
            require(!Ice::reversePending(stun),"do not reuse a past invitation");
            if(simultaneous){
                require(std::fgets(code,sizeof code,stdin) && Ice::joinRoom(code,stun),"initial contact");
                require(Ice::reversePending(stun) && !Ice::sharedGuest(),"switch to simultaneous checks");
            }else require(Ice::createGuestLink(stun) && !Ice::sharedHost(),"guest listener");
            DWORD since=GetTickCount();
            while(!Ice::roomCode() && GetTickCount()-since<12000)Sleep(2);
            require(Ice::roomCode() && !Ice::setUnlimited(true),"guest link lifetime");
            pasted=GetTickCount();
            std::puts(Ice::roomCode());std::fflush(stdout);
            // A host may receive the link after the first 30 s ICE probe.
            while(!Ice::pollGuestLink() && Ice::waitingForHost() && GetTickCount()-pasted<60000)Sleep(2);
            require(Ice::sharedGuest() && Ice::count()==1 && !Ice::waitingForHost() && !Ice::roomCode(),"single-use reverse link");
        }
        SecureZeroMemory(code,sizeof code);
        return pasted;
    }
    if(hostRole){
#ifdef NEXO_FILTER_TEST
        if(std::getenv("NEXO_TEST_LEASE_PORT")){
            require(!stun && Ice::createRoom(Ice::AddressMode::RouterOnly) && Ice::testRouterLease(),"one-link router only");
        }else
#endif
        require(Ice::createRoom(stun),"create lobby without a guest");
        DWORD since=GetTickCount();
        while(!Ice::roomCode() && GetTickCount()-since<30000)Sleep(2);
        require(Ice::roomCode() && Ice::remaining() && Ice::remaining()<=60,"default link");
        strcpy_s(code,Ice::roomCode());
        require(Ice::setUnlimited(true) && Ice::unlimited() && !std::strcmp(code,Ice::roomCode()),"keep same URL");
        require(Ice::setUnlimited(false) && Ice::remaining() && !std::strcmp(code,Ice::roomCode()),"restart clock");
        require(Ice::renewRoom() && std::strcmp(code,Ice::roomCode()) && Ice::setUnlimited(true),"new URL");
        require(Ice::inboundContact()==Ice::Contact::Idle && !Ice::count(),"no guest before paste");
#ifdef NEXO_FILTER_TEST
        if(std::getenv("NEXO_TEST_MAPPED"))
            require(Ice::publicRoute() && !Ice::waitingForHost(),"external candidate in room invitation");
#endif
        std::puts(Ice::roomCode());std::fflush(stdout);
        // Withhold host service without simulating an ICE or DTLS success.
        if(waitMs)Sleep(waitMs);
    }else{
        require(std::fgets(code,sizeof code,stdin)!=nullptr,"read room link");
        Ice::JoinClock clock{};
        pasted=GetTickCount();
        clock.start(pasted);
        char clean[Ice::maxCode]{};
        clipboardCases(code,clean);
        require(!Ice::joinRoom(zombies?"nexo-bo1-1.4.2-s2://zm/guest/abc":"nexo-bo1-1.4.2-s2://mp/guest/abc",false) &&
                Ice::linkIssue()==Ice::LinkIssue::NeedRoom,"need a room link");
        require(Ice::joinRoom(clean,stun),"join by room link");
#ifdef NEXO_FILTER_TEST
        if(std::getenv("NEXO_TEST_MAPPED"))require(Ice::publicRoute() && !Ice::waitingForHost(),"mapped candidate without a guest link");
#endif
        SecureZeroMemory(clean,sizeof clean);
        SecureZeroMemory(code,sizeof code);
        for(;;){
            const unsigned now=GetTickCount();
            if(!clock.remaining(now)){
                require(clock.retry(now) && Ice::retryRoomRoute(clock.remaining(now)),"automatic route retry");
                continue;
            }
            const auto state=Ice::phase();
            if(state==Ice::Phase::Connected)break;
            require(state!=Ice::Phase::Failed || !clock.remaining(GetTickCount()),"shared route failed early");
            Sleep(2);
        }
        require(clock.retrying==(waitMs>Ice::roomCheckMs),"expected join attempt");
        require(Ice::keep() && Ice::sharedGuest() && Ice::count()==1,"shared route");
        require(!Ice::retryRoomRoute(Ice::roomRetryWindowMs),"no retry after admission");
    }
    SecureZeroMemory(code,sizeof code);
    return pasted;
}
void exercise(bool hostRole,bool longPassword,int guestCount,const char *destination,bool ice,bool stun,bool gaps,bool deny,bool room,unsigned waitMs,bool reverse){
    const std::string synthetic=longPassword?std::string(1024*1024,'A'):std::string{};
    WSADATA wsa{};
    require(!WSAStartup(MAKEWORD(2,2),&wsa),"Winsock");
    Endpoint here{},peer{};
    char hostText[32]{};
    DWORD pasted=0,routeMs=0,verifiedMs=0;
    if(ice){
        if(hostRole){require(prepare(),"host adapter");setListed(false);}
        else refresh();
        const int links=hostRole?guestCount:1;
        require(links>0 && links<seats,"guest count");
        if(room){
#ifdef NEXO_FILTER_TEST
            if(std::getenv("NEXO_TEST_OPTOUT"))Ice::setBridgeOnly(true);
#endif
            pasted=shareRoom(hostRole,stun,waitMs,reverse,gaps);
#ifdef NEXO_FILTER_TEST
            if(std::getenv("NEXO_TEST_UDP_PAIR"))
                require(!Ice::publicRoute() && !Ice::testAgents(),"no route or UDP agent before DTLS");
#endif
            if(!hostRole)routeMs=GetTickCount()-pasted;
        }
        else for(int i=0;i<links;++i)if(!pairIce(hostRole,stun,deny)){
            require(deny,"expected block test");
            Ice::reset();stop();
#ifdef NEXO_FILTER_TEST
            Ice::testDrainWorkers();
#endif
            WSACleanup();
            std::puts("{\"blocked\":true}");
            return;
        }
        if(!room)require(Ice::count()==links,"all direct links connected");
        here.ip=INADDR_LOOPBACK;peer=Ice::host;
    }else if(hostRole){
        require(prepare(),"active local adapter");
        setListed(false);
        address(hostText,3074);
        require(parse(hostText,here),"local IPv4");
    }else{
        refresh();
        // Never send probes to another machine, even with a hand-edited argument.
        require(parse(destination,peer) && secureLocalTarget(peer,peer),"local host endpoint");
        here.ip=peer.ip;
    }
    ip_socket=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
    u_long one=1;
    require(ip_socket!=INVALID_SOCKET && !ioctlsocket(ip_socket,FIONBIO,&one),"nonblocking UDP");
    sockaddr_in sa{};
    sa.sin_family=AF_INET;
    sa.sin_addr.s_addr=htonl(here.ip);
    require(!bind(ip_socket,reinterpret_cast<sockaddr*>(&sa),sizeof sa),"bind to this PC");
    int len=sizeof sa;
    require(!getsockname(ip_socket,reinterpret_cast<sockaddr*>(&sa),&len),"ephemeral port");
    here.port=ntohs(sa.sin_port);
    here.format(hostText);
    const DWORD beganAt=GetTickCount();
    if(hostRole){
        require(secureHost(synthetic.c_str()),"start host");
        activate();
        markInProgress();
        if(!ice)std::printf("BOUND %s\n",hostText);
        std::fflush(stdout);
    }else require(secureBegin(peer),"begin client");
    RoomInfo roster{};
    roster.server.address=here;
    strcpy_s(roster.server.name,"Host1");
    strcpy_s(roster.server.map,zombies?"zombie_theater":"mp_nuked");
    strcpy_s(roster.server.mode,zombies?"zom":"tdm");
    roster.server.players=1;
    strcpy_s(roster.players[0].name,"Host1");
    roster.players[0].rank=zombies?0:37;
    // Exercise both states over DTLS and ensure the high bit does not
    // change the display rank or the size of the record.
    roster.players[0].loading=longPassword;
    if(hostRole){
        roster.session=1;
        RoomPacket check{};
        constexpr size_t firstRank=roomBase+Beacon{}.size()+maxName+1;
        require(roomResponse(roster,1,zombies,check) &&
                check[firstRank]==(roster.players[0].rank | (longPassword?0x80:0)),
                "room loading bit");
    }
    std::set<unsigned> finished;
    unsigned routes[seats]{};
    bool requested=false,submitted=false;
    unsigned replies=0, offers=0, exchanges=0, records=0;
    unsigned delayed=0, skipped=0;
    bool holdPace=false;
#ifdef NEXO_FILTER_TEST
    bool relayed=false,upgraded=false,restored=false;
    std::set<unsigned> finalBarrier;
    const bool udpPair=std::getenv("NEXO_TEST_UDP_PAIR")!=nullptr;
    const bool expectDirect=std::getenv("NEXO_TEST_DIRECT") || std::getenv("NEXO_TEST_UPGRADE");
    // NEXO_TEST_TURN also enables the loopback-only candidate validator.
    // No TURN service, allocation or credentials are used for UDP pairs.
    const char *turn=udpPair?nullptr:std::getenv("NEXO_TEST_TURN");
    if(udpPair && std::getenv("NEXO_TEST_LOST"))holdPace=true;
    const bool restart=turn && !std::strcmp(turn,"restart");
    const bool cut=restart || (turn && !std::strcmp(turn,"cut"));
    const bool recover=turn && !std::strcmp(turn,"recover");
    const bool latency=turn && !std::strcmp(turn,"latency");
    const bool refused=turn && !std::strcmp(turn,"denied");
    const bool punch=turn && (!std::strcmp(turn,"punch") || !std::strcmp(turn,"stream-direct"));
    const bool stream=turn && (!std::strcmp(turn,"stream") || !std::strcmp(turn,"stream-direct"));
    GameStream game;
    const bool mixed=turn && !std::strcmp(turn,"mixed");
    unsigned turnEchoes=0,observed[3]{};
    DWORD cutAt=0,restoredMs=0,stableAt=0;
#else
    constexpr bool restart=false;
#endif
    DWORD sentAt=beganAt-500,firstReply=0;
    // Synthetic client only. Measure from first submission, including retries.
    // These samples include local scheduling and both authenticated endpoints.
    Clock::time_point echoStart{};
    bool outstanding=false;
    std::vector<long long> roundTrips;
    const bool soak=room && std::getenv("NEXO_TEST_SOAK");
    const bool refresh=soak && std::getenv("NEXO_TEST_REFRESH");
    const unsigned echoCount=refresh?990:soak?265:restart?155:normalEchoCount;
    DWORD idleAt=0;
    bool resumed=false;
    if(soak && hostRole)require(Ice::setUnlimited(false),"start one-minute invitation");
    DWORD lastReply=0;
    Samples tick,receive,send;
    auto transmit=[&](Endpoint to,const Bytes *msg){
        bool ok=send.run([&]{return secureSend(to,msg,payloadSize);});
#ifdef NEXO_FILTER_TEST
        // A transient lack of a writable socket can drop a game datagram.
        // The unchanged sequence must still arrive over this DTLS session.
        if(!ok && std::getenv("NEXO_TEST_RECONNECT") && secureReady(to))return;
#endif
        require(ok,"DTLS write");
    };
    while(GetTickCount()-beganAt<(refresh?710000u:soak?160000u:restart?40000u:25000u)){
        if(room && hostRole)Ice::service(seats-1);
#ifdef NEXO_FILTER_TEST
        if(std::getenv("NEXO_TEST_UPGRADE")){
            const auto usage=Ice::routesInUse();
            if(usage.web){relayed=true;if(upgraded)restored=true;}
            if(relayed && usage.direct)upgraded=true;
        }
#endif
        auto phase=tick.run([]{secureTick();return secureState();});
        require(phase!=SecureState::Failed,"secure state");
        if(phase==SecureState::Password){
            require(!hostRole && longPassword && !submitted,"password request");
            require(secureSubmit(synthetic.c_str()),"submit test passphrase");
            submitted=true;
        }
        if(!hostRole && !requested && secureReady(peer)){
            if(room){
                // A plaintext control from the selected address cannot close
                // a live DTLS room or switch its state.
                auto end=roomMessage(RoomType::Ended,1,zombies);
                require(!secureReceive(peer,end.data(),int(end.size()),int(end.size())) &&
                    secureReady(peer) && secureState()==SecureState::Ready,"reject bare close");
            }
            require(submitted==longPassword && requestRoom(peer),"authenticated room request");
            requested=true;
        }
        // Keep the same session while the client stops asking for room
        // updates and sending input for longer than the 120 s idle timeout.
        // Authenticated transport checks must suffice without a new link.
        if(refresh && !hostRole && replies==5 && !idleAt)idleAt=GetTickCount();
        const bool paused=idleAt && GetTickCount()-idleAt<125000;
        if(idleAt && !paused && !resumed){
            require(secureReady(peer) && requestRoom(peer),"resume idle association");
            resumed=true;
        }
        // A direct link may become ready before the map has a host slot.
        if(hostRole){
            if(!ice || longPassword || GetTickCount()-beganAt>=2700)publish(&roster.server,&roster);
        }else if(!paused)publish(nullptr);
        if(!paused && !hostRole && requested && roomInfo(peer)){
#ifdef NEXO_FILTER_TEST
            const bool awaitUdp=udpPair && expectDirect;
            const bool wantTurn=!awaitUdp && !punch;
            if((turn || awaitUdp) && !refused && !stableAt && Ice::testUsingAlternate(peer,wantTurn))
                stableAt=GetTickCount();
            // Wait for the route under test only before the first frame.
            // A running game must continue to produce input on the backup.
            const bool canPlay=(!turn && !awaitUdp) || refused || replies || (stream && game.sent) ||
                (stableAt && GetTickCount()-stableAt>=450 && Ice::testUsingAlternate(peer,wantTurn));
#else
            const bool canPlay=true;
#endif
            const auto &v=*roomInfo(peer);
            require(!std::strncmp(v.server.name,longPassword?"KEY ":"LAN ",4) &&
                std::strcmp(v.server.name,"Host1"),"public session label");
            require(v.inProgress && v.session && v.server.players==1 && v.players[0].loading==longPassword &&
                v.players[0].rank==roster.players[0].rank &&
                !std::strcmp(v.players[0].name,"Host1"),"private roster");
            if(room && !verifiedMs)verifiedMs=GetTickCount()-pasted;
            auto sendInput=[&](unsigned number){
                Bytes payload[payloadSize];
                std::memset(payload,90,sizeof payload);
                putRoomInt(payload,number);
                if(ice)putRoomInt(payload+4,guestCount);
                transmit(peer,payload);
            };
#ifdef NEXO_FILTER_TEST
            const bool canEcho=canPlay && (!stream || game.run(sendInput));
#else
            const bool canEcho=canPlay;
#endif
            if(canEcho && GetTickCount()-sentAt>=(soak?500u:100u)){
                sentAt=GetTickCount();
                if(!outstanding){
                    echoStart=Clock::now();
                    outstanding=true;
                }
                sendInput(replies+1);
            }
        }
        for(int i=0;i<64;++i){
            sockaddr_in from{};len=sizeof from;
            Bytes wire[65536];
            Endpoint route{};
            int n=ice?Ice::receive(route,wire,sizeof wire):recvfrom(ip_socket,reinterpret_cast<char*>(wire),sizeof wire,0,reinterpret_cast<sockaddr*>(&from),&len);
            if(ice){
                if(!n)break;
                from.sin_addr.s_addr=htonl(route.ip);from.sin_port=htons(static_cast<u_short>(route.port));
            }
            if(n<0){
                const int error=WSAGetLastError();
                if(error==WSAEWOULDBLOCK)break;
                // A completed guest can close its port before the other guests
                // finish. WinSock then reports an asynchronous UDP port reset.
                // Keep requiring all 48 replies for every guest.
                if(error==WSAECONNRESET && hostRole && !finished.empty())continue;
                std::fprintf(stderr,"WinSock read error %d, completed %zu\n",error,finished.size());
                require(false,"UDP read");break;
            }
            const Endpoint remote{ntohl(from.sin_addr.s_addr),ntohs(from.sin_port)};
            require((ice?Ice::live(remote.ip):remote.ip==here.ip) && (hostRole || remote==peer),"datagram from this fixture");
            require(n!=int(payloadSize) && n!=int(RoomPacket{}.size()),"unexpected bare payload length");
            // Inspect only our fixture's own UDP input before it reaches the adapter.
            if(n==sizeof(Hello) && !std::memcmp(wire,NexoVersion::hello,8)){
                require(getRoomInt(wire+52)==NexoVersion::release,"exact handshake release");
                ++offers;
            }else if(Dtls::isExchange(wire,size_t(n))){
                require(n>25 && n<=355 && wire[8]>=1 && wire[8]<=4,"J-PAKE envelope");
                ++exchanges;
            }else{
                require(Dtls::isRecord(wire,size_t(n)),"unexpected wire format");
                if(Dtls::isProtected(wire,size_t(n))){
                    require(n>=int(Dtls::wireSize(1)) && (wire[0]&0xfc)==0x3c,"DTLS application record");
                    ++records;
                }
            }
            // Only this local fixture drops incoming records. Its test messages
            // retry after 100 ms, unlike the game's time-sensitive UDP input.
            if(room && gaps && !hostRole && !verifiedMs){
                // Simulate a poor downstream path during admission as well:
                // lose the first hello and the first encrypted roster reply.
                if((n==sizeof(Hello) && offers==1) || (Dtls::isProtected(wire,size_t(n)) && records==1)){
                    ++skipped;continue;
                }
                ++delayed;Sleep(80+(offers+exchanges+records)%41);
            }
            if(gaps && !hostRole && Dtls::isProtected(wire,size_t(n))){
                if(records%11==0){++skipped;continue;}
                if(records%7==0){++delayed;Sleep(12+(records%19));}
            }
#ifdef NEXO_FILTER_TEST
            const auto incoming=Ice::testIncoming();
            if(udpPair && incoming!=2)require(secureReady(remote),"UDP only on a verified association");
            if(!hostRole && incoming==1 && ((recover && cutAt && GetTickCount()-cutAt<700) ||
                                            (stream && game.block()))){
                ++skipped;
                continue;
            }
#endif
            const int plain=receive.run([&]{return secureReceive(remote,wire,n,sizeof wire);});
            if(plain<=0)continue;
            require(secureReady(remote),"only deliver after handshake");
            if(roomPacket(reinterpret_cast<unsigned char*>(&from.sin_addr.s_addr),remote.port,wire,plain))continue;
            require(plain==int(payloadSize),"game packet size");
            if(room && hostRole){
                unsigned id=getRoomInt(wire+4);
                require(id>0 && id<=unsigned(guestCount),"guest number");
                for(unsigned i=1;i<seats;i++)if(i!=id)require(routes[i]!=remote.ip,"shared route collision");
                if(!routes[id])routes[id]=remote.ip;
                require(routes[id]==remote.ip,"guest changed route");
            }else if(ice)require(getRoomInt(wire+4)==(hostRole?remote.ip-Ice::host.ip:unsigned(guestCount)),
                           "message delivered to its own ICE guest");
            for(int j=ice?8:4;j<plain;++j)require(wire[j]==90,"game payload contents");
            const unsigned sequence=getRoomInt(wire);
#ifdef NEXO_FILTER_TEST
            if(stream && sequence>=GameStream::base){
                require(sequence-GameStream::base<GameStream::count &&
                        game.seen.insert(sequence).second,"no duplicate or spurious game frame");
                if(incoming==2)++game.web;
                else ++game.other;
                const auto t=Clock::now();
                if(game.seen.size()>1){
                    const long long gap=std::chrono::duration_cast<std::chrono::milliseconds>(t-game.last).count();
                    game.maxGap=(std::max)(game.maxGap,gap);
                    if(gap>180)std::fprintf(stderr,"Stream gap %s at frame=%u gap=%lld route=%u\n",
                        hostRole?"host":"guest",sequence-GameStream::base,gap,incoming);
                }
                game.last=t;
                if(hostRole)transmit(remote,wire);
                continue;
            }
            if((turn || udpPair) && sequence<=echoCount && (hostRole || sequence==replies+1)){
                // Count only game data accepted by DTLS, excluding copies,
                // room metadata, probes and all failed authentication attempts.
                require(incoming<3,"game arrival on a known path");
                ++observed[incoming];
                if(incoming==1 && Ice::testUsingAlternate(remote,true))++turnEchoes;
            }
            if(!hostRole && (recover || latency) && sequence==7 && !cutAt){
                cutAt=GetTickCount();
                holdPace=true;
                if(latency){
                    FILE *mark=nullptr;
                    require(!fopen_s(&mark,std::getenv("NEXO_TEST_SLOW"),"wb") && mark,"start UDP delay");
                    std::fclose(mark);
                }
            }
            if(!hostRole && (recover || latency) && cutAt && incoming==2 && !restoredMs)restoredMs=GetTickCount()-cutAt;
            if(!hostRole && cut && sequence==12 && !cutAt){
                if(restart)holdPace=true;
                FILE *mark=nullptr;
                require(!fopen_s(&mark,std::getenv("NEXO_TEST_TURN_STOP"),"wb") && mark,"mark TURN cut");
                std::fclose(mark);cutAt=GetTickCount();
                while(GetFileAttributesA(std::getenv("NEXO_TEST_TURN_STOPPED"))==INVALID_FILE_ATTRIBUTES){
                    require(GetTickCount()-cutAt<3000,"TURN server shutdown");Sleep(1);
                }
            }
            if(!hostRole && cut && cutAt && sequence>12 && !restoredMs)restoredMs=GetTickCount()-cutAt;
            if(hostRole && sequence==7 && std::getenv("NEXO_TEST_RECONNECT")){
                require(Ice::renewRoom() && Ice::unlimited(),"rotate invitation without dropping existing guests");
            }
#endif
            // Do not close the host socket while the last reply is still in
            // flight. Confirm delivery per UDP port (or per virtual ICE peer).
            if(hostRole && sequence==echoCount+1){
                finished.insert(ice?remote.ip:remote.port);
                continue;
            }
            require(sequence && sequence<=echoCount,"echo sequence");
            if(hostRole){
#ifdef NEXO_FILTER_TEST
                // Keep faster clients pumping probes until the last guest is
                // here. Otherwise early exits look like valid path losses.
                if(room && std::getenv("NEXO_TEST_BRIDGE") && guestCount>1 && sequence==echoCount){
                    finalBarrier.insert(remote.ip);
                    if(finalBarrier.size()!=size_t(guestCount))continue;
                }
#endif
                transmit(remote,wire);
            }else if(sequence==replies+1){
                if(outstanding){
                    roundTrips.push_back(std::chrono::duration_cast<std::chrono::microseconds>(
                        Clock::now()-echoStart).count());
                    outstanding=false;
                }
                ++replies;
                lastReply=GetTickCount()-beganAt;
                if(replies==echoCount){
                    putRoomInt(wire,echoCount+1);
                    transmit(peer,wire);
                    break;
                }
                if(!soak)sentAt=GetTickCount()-(holdPace?0u:100u);
            }
            if(!firstReply)firstReply=GetTickCount()-beganAt;
        }
        if(hostRole?finished.size()==size_t(guestCount):replies==echoCount)break;
        Sleep(1);
    }
    if(gaps)std::fprintf(stderr,"Gap test %s replies=%u complete=%zu dropped=%u delayed=%u records=%u\n",
                        hostRole?"host":"guest",replies,finished.size(),skipped,delayed,records);
#ifdef NEXO_FILTER_TEST
    if((turn || udpPair) && (std::getenv("NEXO_TEST_PATH_TRACE") || (hostRole?finished.size()!=size_t(guestCount):replies!=echoCount)))Ice::testTrace();
#endif
    require(hostRole?finished.size()==size_t(guestCount):replies==echoCount,"transport timeout");
    if(soak){
        require(GetTickCount()-beganAt>=130000,"session past 120 seconds");
        if(refresh)require(GetTickCount()-beganAt>=601000 && (hostRole || resumed),"real allocation refresh and idle resume");
        if(hostRole)require(!Ice::roomCode() && !Ice::remaining(),"expired invitation with active guest");
    }
#ifdef NEXO_FILTER_TEST
    if(std::getenv("NEXO_TEST_BRIDGE")){
        if(udpPair){
            require(!observed[0],"no initial unverified ICE path");
            if(expectDirect){
                require(observed[1] && Ice::testAgents(),"verified game delivery on upgraded UDP path");
                if(std::getenv("NEXO_TEST_LOST"))require(observed[2],"game delivery on fallback path");
                else require(observed[1]>=echoCount/2,"UDP carried the game");
            }else if(hostRole && std::getenv("NEXO_TEST_MIXED")){
                require(observed[1]>=echoCount/2 && observed[2]>=echoCount && Ice::testAgents()==1,
                        "only the consenting guest received an ICE route");
            }else require(!Ice::testAgents() && !observed[1] && observed[2]>=echoCount,
                          "private route without ICE agents or UDP candidates");
        }
        if(turn){
            auto usage=Ice::routesInUse();
            if(stream){
                std::fprintf(stderr,"Stream %s accepted=%zu/%u web=%u udp=%u max_gap_ms=%lld max_ms=%.2f/%.2f/%.2f\n",
                    hostRole?"host":"guest",game.seen.size(),GameStream::count,game.web,game.other,game.maxGap,
                    tick.maxUs/1000,receive.maxUs/1000,send.maxUs/1000);
                require(game.seen.size()>=GameStream::count*95/100 && game.other>=200,"game stream delivery");
                if(!hostRole)require(skipped && game.web>=40 && game.maxGap<350,"bounded fallback during play");
            }
            if(mixed){
                require(hostRole && usage.direct==1 && usage.turn==1 && usage.web==1,"three simultaneous verified routes");
                require(turnEchoes>=echoCount/2 && observed[1]>=echoCount && observed[2]>=echoCount/2,"mixed game delivery");
            }else if(punch)require(!turnEchoes && observed[1]>=echoCount/2 && usage.direct &&
                                 !usage.turn && !usage.web,"second UDP path without a TURN account");
            else if(refused)require(!turnEchoes && !observed[1] && usage.web && observed[2]>=echoCount/2,"invalid TURN password, WebSocket only");
            else if(latency){
                require(usage.turn && observed[1]>=10 && observed[2]>=4,"adapt to sustained RTT change and restore TURN");
                if(!hostRole)require(restoredMs && restoredMs<3000,"use backup while TURN latency is high");
            }else if(recover){
                // Only the guest's downstream was interrupted. The host
                // may still receive every request through TURN.
                if(!hostRole)require(skipped && restoredMs && restoredMs<1000 && observed[2]>=3,"backup for one-way loss");
                require(usage.turn && observed[1]>=10,"relay recovered without rejoining");
            }else if(restart){
                require(usage.turn && turnEchoes>=25 && observed[2]>=25,"rebuild TURN allocation after server restart");
            }else if(cut){
                require(turnEchoes>=6 && observed[1]>=6 && observed[2]>=20 && usage.web,"live TURN to WebSocket");
                if(!hostRole)require(restoredMs && restoredMs<3000,"timely fallback");
            }else require(turnEchoes>=(hostRole?guestCount:1)*echoCount/2 && observed[1]>=echoCount/2 && usage.turn,"verified TURN records");
        }else if(std::getenv("NEXO_TEST_UPGRADE")){
            require(relayed && upgraded,"automatic ICE upgrade after secure entry");
            if(std::getenv("NEXO_TEST_LOST"))require(restored,"fallback after UDP mapping loss");
        }else if(hostRole && std::getenv("NEXO_TEST_MIXED")){
            require(guestCount==2 && Ice::relayCount()==1,"one direct guest and one bridged guest");
        }else if(std::getenv("NEXO_TEST_DIRECT")){
            require(!Ice::relayCount(),"direct ICE should carry the game");
        }else require(Ice::relayCount()==(hostRole?guestCount:1),"confirmed WebSocket forwarding");
        Sleep(150); // last reply also has to leave the bounded transmit queue
    }
#endif
    if(room && hostRole && !reverse){
        if(!soak && !std::getenv("NEXO_TEST_RECONNECT"))
            require(Ice::inboundContact()!=Ice::Contact::Idle,"current link recorded a valid inbound request");
        require(Ice::renewRoom() && Ice::inboundContact()==Ice::Contact::Idle,"new invitation clears request status");
    }
    require(offers && exchanges>=2 && records>=echoCount,"missing control or application records");
    if(gaps && !hostRole)require(skipped>=4 && delayed>=5,"exercise loss and delay");
    std::printf("{\"skipped\":%u,\"delayed\":%u,",skipped,delayed);
#ifdef NEXO_FILTER_TEST
    if(turn || udpPair)std::printf("\"turn_echoes\":%u,\"recovery_ms\":%lu,\"observed\":[%u,%u,%u],",
                        turnEchoes,restoredMs,observed[0],observed[1],observed[2]);
#endif
    if(room && !hostRole){
        std::printf("\"echo_span_ms\":%lu,",lastReply-firstReply);
        require(verifiedMs && verifiedMs>=routeMs,"timing includes route and verified roster");
        std::printf("\"route_ms\":%lu,\"verified_ms\":%lu,",routeMs,verifiedMs);
    }
    if(!hostRole && !roundTrips.empty()){
        std::printf("\"rtt_us\":[");
        for(size_t i=0;i<roundTrips.size();++i)std::printf("%s%lld",i?",":"",roundTrips[i]);
        std::printf("],");
    }
    std::printf("\"hello_rx\":%u,\"pake_rx\":%u,\"app_rx\":%u,",offers,exchanges,records);
    std::printf("\"first_reply_ms\":%lu,\"elapsed_ms\":%lu,\"tick_max_us\":%.2f,"
        "\"receive_max_us\":%.2f,\"send_max_us\":%.2f,\"ticks\":%u,\"reads\":%u,\"writes\":%u}\n",
        firstReply,GetTickCount()-beganAt,tick.maxUs,receive.maxUs,send.maxUs,tick.count,receive.count,send.count);
    secureStop();
    require(!Ice::active(),"release all routes");
    stop();
#ifdef NEXO_FILTER_TEST
    Ice::testDrainWorkers();
#endif
    closesocket(ip_socket);
    ip_socket=INVALID_SOCKET;
    WSACleanup();
}
}
int main(int argc,char **argv){
    // Match the engine's timer request only during an explicit local benchmark.
    struct Timer {
        bool on=std::getenv("NEXO_TEST_GAME_TIMER")!=nullptr;
        Timer(){if(on)qa::require(timeBeginPeriod(1)==TIMERR_NOERROR,"timer");}
        ~Timer(){if(on)timeEndPeriod(1);}
    } timer;
    NexoLan::Lobby::Visitor visitor{};
    visitor.answered(7,200);
    visitor.answered(7,500);
    qa::require(!visitor.present,"unanswered retry must not register as a guest");
    visitor.answered(8,600);
    qa::require(visitor.present && visitor.seen==600,"fresh roster confirmation");
    visitor.answered(8,700);
    qa::require(visitor.seen==600,"duplicate cannot keep a visitor alive");
    visitor.answered(9,700+NexoLan::expireMs);
    qa::require(!visitor.present,"stale confirmation rejected");
    if(argc==1){qa::checkDerivation();qa::checkConfirmations();qa::checkPending();return 0;}
#ifdef NEXO_FILTER_TEST
    if(argc==2 && !std::strcmp(argv[1],"bridge-unavailable")){
        using namespace NexoLan;
        WSADATA wsa{};
        qa::require(std::getenv("NEXO_TEST_BRIDGE_PORT") && !WSAStartup(MAKEWORD(2,2),&wsa),
                    "loopback bridge settings");
        qa::require(Ice::createRoom(Ice::AddressMode::Internet),"begin private bootstrap");
        const DWORD start=GetTickCount();
        while(Ice::bridgeState()!=Ice::BridgeState::Unavailable && GetTickCount()-start<5000){
            qa::require(!Ice::roomCode() && !Ice::publicRoute(),"no URL before bridge connection");
            Sleep(5);
        }
        qa::require(Ice::bridgeState()==Ice::BridgeState::Unavailable && !Ice::roomCode() &&
                    !Ice::publicRoute() && !Ice::testAgents(),"no fallback to offering candidates");
        Ice::reset();
        Ice::testDrainWorkers();
        WSACleanup();
        return 0;
    }
    if(argc==2 && !std::strcmp(argv[1],"bridge-packets")){
        qa::require(NexoLan::Ice::testBridgePackets(),"bridge packet checks");
        std::puts("PASS bridge challenge, rotation, tampering, replay, sender update, probes and queue limits");
        return 0;
    }
    if(argc==2 && !std::strcmp(argv[1],"blocked")){qa::blockedRoom();return 0;}
#endif
    if(argc!=4 || (std::strcmp(argv[1],"host") && std::strcmp(argv[1],"guest")))return 2;
    const bool host=!std::strcmp(argv[1],"host");
    const bool ice=std::strstr(argv[2],"ice")!=nullptr;
    const int countOrGuestIndex=(host || ice)?std::atoi(argv[3]):0;
    qa::exercise(host,!!std::strstr(argv[2],"long"),countOrGuestIndex,argv[3],ice,
                 !!std::strstr(argv[2],"stun"),!!std::strstr(argv[2],"gaps"),!!std::strstr(argv[2],"deny"),
                 !!std::strstr(argv[2],"shared"),std::strstr(argv[2],"delayed")?NexoLan::Ice::roomCheckMs+2000u:0u,
                 !!std::strstr(argv[2],"reverse"));
}
