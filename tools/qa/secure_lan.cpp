// Standalone Win32 transport fixture. Link with bo1_lan.cpp and bo1_dtls.cpp.
// Include the secure transport once here for the private PBKDF2 test seam.
namespace NexoLan {
static bool ownsChannel=false;
bool gameTransportOwned() { return ownsChannel; }
}
#include "bo1_secure.cpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>

SOCKET ip_socket=INVALID_SOCKET;
namespace qa {
using namespace NexoLan;
using Clock=std::chrono::steady_clock;
constexpr size_t payloadSize=1264;
constexpr unsigned echoCount=48;

void require(bool ok,const char *what){
    if(ok)return;
    std::fprintf(stderr,"FAIL %s (%s)\n",what,secureError());
    std::exit(1);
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
        wrong[7]=wrong[7]=='m'?'z':'m';
        require(!Ice::connect(wrong) && Ice::phase()==Ice::Phase::Pass,"wrong game does not count");
        strcpy_s(wrong,in);
        auto *tag=std::strstr(wrong,"/join/")+6;
        *tag=*tag=='A'?'B':'A';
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
        require(!Ice::importCode(false,false,"nexo://mp/join/a nexo://mp/join/b") &&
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
DWORD shareRoom(bool hostRole,bool stun,unsigned waitMs){
    DWORD pasted=0;
    char code[Ice::maxCode]{};
    if(hostRole){
        require(Ice::createRoom(stun),"create lobby without a guest");
        DWORD since=GetTickCount();
        while(!Ice::roomCode() && GetTickCount()-since<30000)Sleep(2);
        require(Ice::roomCode() && Ice::remaining() && Ice::remaining()<=60,"default link");
        strcpy_s(code,Ice::roomCode());
        require(Ice::setUnlimited(true) && Ice::unlimited() && !std::strcmp(code,Ice::roomCode()),"keep same URL");
        require(Ice::setUnlimited(false) && Ice::remaining() && !std::strcmp(code,Ice::roomCode()),"restart clock");
        require(Ice::renewRoom() && std::strcmp(code,Ice::roomCode()) && Ice::setUnlimited(true),"new URL");
        std::puts(Ice::roomCode());std::fflush(stdout);
        // Withhold host service without simulating an ICE or DTLS success.
        if(waitMs)Sleep(waitMs);
    }else{
        require(std::fgets(code,sizeof code,stdin)!=nullptr,"read room link");
        Ice::JoinClock clock{};
        pasted=GetTickCount();
        clock.start(pasted);
        require(Ice::joinRoom(code,stun),"join by room link");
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
void exercise(bool hostRole,bool longPassword,int guestCount,const char *destination,bool ice,bool stun,bool gaps,bool deny,bool room,unsigned waitMs){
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
            pasted=shareRoom(hostRole,stun,waitMs);
            if(!hostRole)routeMs=GetTickCount()-pasted;
        }
        else for(int i=0;i<links;++i)if(!pairIce(hostRole,stun,deny)){
            require(deny,"expected block test");
            Ice::reset();stop();WSACleanup();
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
    DWORD sentAt=beganAt-500,firstReply=0;
    Samples tick,receive,send;
    auto transmit=[&](Endpoint to,const Bytes *msg){
        require(send.run([&]{return secureSend(to,msg,payloadSize);}),"DTLS write");
    };
    while(GetTickCount()-beganAt<25000){
        if(room && hostRole)Ice::service(seats-1);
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
        // A direct link may become ready before the map has a host slot.
        if(hostRole){
            if(!ice || longPassword || GetTickCount()-beganAt>=2700)publish(&roster.server,&roster);
        }else publish(nullptr);
        if(!hostRole && requested && roomInfo(peer)){
            const auto &v=*roomInfo(peer);
            require(!std::strncmp(v.server.name,longPassword?"KEY ":"LAN ",4) &&
                std::strcmp(v.server.name,"Host1"),"public session label");
            require(v.inProgress && v.session && v.server.players==1 && v.players[0].loading==longPassword &&
                v.players[0].rank==roster.players[0].rank &&
                !std::strcmp(v.players[0].name,"Host1"),"private roster");
            if(room && !verifiedMs)verifiedMs=GetTickCount()-pasted;
            if(GetTickCount()-sentAt>=100){
                sentAt=GetTickCount();
                Bytes payload[payloadSize];
                std::memset(payload,90,sizeof payload);
                putRoomInt(payload,replies+1);
                if(ice)putRoomInt(payload+4,guestCount);
                transmit(peer,payload);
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
            if(n==sizeof(Hello) && !std::memcmp(wire,"T5P1NXD2",8)){
                require(emptyBytes(wire+52,32),"reserved handshake bytes");
                ++offers;
            }else if(Dtls::isExchange(wire,size_t(n))){
                require(n>25 && n<=355 && wire[8]>=1 && wire[8]<=4,"J-PAKE envelope");
                ++exchanges;
            }else{
                require(n>=13 && wire[0]>=20 && wire[0]<=23 && wire[1]==0xfe &&
                        (wire[2]==0xfd || wire[2]==0xff),"unexpected wire format");
                if(wire[0]==23){
                    require(n>=38 && wire[2]==0xfd,"DTLS application record");
                    ++records;
                }
            }
            // Only this local fixture drops incoming records. Its test messages
            // retry after 100 ms, unlike the game's time-sensitive UDP input.
            if(room && gaps && !hostRole && !verifiedMs){
                // Simulate a poor downstream path during admission as well:
                // lose the first hello and the first encrypted roster reply.
                if((n==sizeof(Hello) && offers==1) || (wire[0]==23 && records==1)){
                    ++skipped;continue;
                }
                ++delayed;Sleep(80+(offers+exchanges+records)%41);
            }
            if(gaps && !hostRole && wire[0]==23){
                if(records%11==0){++skipped;continue;}
                if(records%7==0){++delayed;Sleep(12+(records%19));}
            }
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
            // Do not close the host socket while the last reply is still in
            // flight. Confirm delivery per UDP port (or per virtual ICE peer).
            if(hostRole && sequence==echoCount+1){
                finished.insert(ice?remote.ip:remote.port);
                continue;
            }
            require(sequence && sequence<=echoCount,"echo sequence");
            if(hostRole){
                transmit(remote,wire);
            }else if(sequence==replies+1){
                ++replies;
                if(replies==echoCount){
                    putRoomInt(wire,echoCount+1);
                    transmit(peer,wire);
                    break;
                }
                sentAt=GetTickCount()-100;
            }
            if(!firstReply)firstReply=GetTickCount()-beganAt;
        }
        if(hostRole?finished.size()==size_t(guestCount):replies==echoCount)break;
        Sleep(1);
    }
    if(gaps)std::fprintf(stderr,"Gap test %s replies=%u complete=%zu dropped=%u delayed=%u records=%u\n",
                        hostRole?"host":"guest",replies,finished.size(),skipped,delayed,records);
    require(hostRole?finished.size()==size_t(guestCount):replies==echoCount,"transport timeout");
    require(offers && exchanges>=2 && records>=echoCount,"missing control or application records");
    if(gaps && !hostRole)require(skipped>=4 && delayed>=5,"exercise loss and delay");
    std::printf("{\"skipped\":%u,\"delayed\":%u,",skipped,delayed);
    if(room && !hostRole){
        require(verifiedMs && verifiedMs>=routeMs,"timing includes route and verified roster");
        std::printf("\"route_ms\":%lu,\"verified_ms\":%lu,",routeMs,verifiedMs);
    }
    std::printf("\"hello_rx\":%u,\"pake_rx\":%u,\"app_rx\":%u,",offers,exchanges,records);
    std::printf("\"first_reply_ms\":%lu,\"elapsed_ms\":%lu,\"tick_max_us\":%.2f,"
        "\"receive_max_us\":%.2f,\"send_max_us\":%.2f,\"ticks\":%u,\"reads\":%u,\"writes\":%u}\n",
        firstReply,GetTickCount()-beganAt,tick.maxUs,receive.maxUs,send.maxUs,tick.count,receive.count,send.count);
    secureStop();
    require(!Ice::active(),"release all routes");
    stop();
    closesocket(ip_socket);
    ip_socket=INVALID_SOCKET;
    WSACleanup();
}
}
int main(int argc,char **argv){
    if(argc==1){qa::checkDerivation();return 0;}
    if(argc!=4 || (std::strcmp(argv[1],"host") && std::strcmp(argv[1],"guest")))return 2;
    const bool host=!std::strcmp(argv[1],"host");
    const bool ice=std::strstr(argv[2],"ice")!=nullptr;
    const int countOrGuestIndex=(host || ice)?std::atoi(argv[3]):0;
    qa::exercise(host,!!std::strstr(argv[2],"long"),countOrGuestIndex,argv[3],ice,
                 !!std::strstr(argv[2],"stun"),!!std::strstr(argv[2],"gaps"),!!std::strstr(argv[2],"deny"),
                 !!std::strstr(argv[2],"shared"),std::strstr(argv[2],"delayed")?NexoLan::Ice::roomCheckMs+2000u:0u);
}
