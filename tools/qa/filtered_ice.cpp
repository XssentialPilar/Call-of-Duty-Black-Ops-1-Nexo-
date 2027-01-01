// Standalone fixture only. Replace the remote ICE candidates with one
// loopback gateway. The game, its invitations and its credentials are unchanged.
#ifndef NEXO_TEST_KEY
#error This file belongs to the loopback test only.
#endif
#define JUICE_STATIC
#include <juice/juice.h>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

static std::atomic<unsigned> createdAgents{0};
static int localSend(juice_agent_t *agent,const char *data,size_t size){
    if(std::getenv("NEXO_TEST_UDP_PAIR") && size>1180){
        std::fprintf(stderr,"FAIL NEXO datagram larger than 1180 bytes\n");
        std::exit(1);
    }
    return juice_send(agent,data,size);
}
// Never send a real STUN query from this fixture. The loopback gateway
// returns a synthetic mapped endpoint and learns the real listener port.
static juice_agent_t *localCreate(const juice_config_t *config){
    ++createdAgents;
    auto fixed=*config;
    // All non-multiplexed sockets must have a joined reader on teardown.
    if(fixed.concurrency_mode!=JUICE_CONCURRENCY_MODE_MUX &&
       fixed.concurrency_mode!=JUICE_CONCURRENCY_MODE_THREAD)std::abort();
    if(std::getenv("NEXO_TEST_TURN") && fixed.concurrency_mode==JUICE_CONCURRENCY_MODE_THREAD){
        if(!std::getenv("NEXO_TEST_BRIDGE_PORT") || !std::getenv("NEXO_TEST_LOOPBACK_PORT"))return nullptr;
        fixed.bind_address="127.0.0.1";
        if(fixed.turn_servers_count && (fixed.turn_servers_count!=1 ||
           std::strcmp(fixed.turn_servers->host,"127.0.0.1")))return nullptr;
    }
    if(std::getenv("NEXO_TEST_BRIDGE") && !std::getenv("NEXO_TEST_DISCOVERY_PORT"))
        fixed.stun_server_host=nullptr;
    if(fixed.stun_server_host){
        auto env=std::getenv("NEXO_TEST_DISCOVERY_PORT");
        int port=env?std::atoi(env):0;
        if(port<1024 || port>65535 || (!std::getenv("NEXO_TEST_MAPPED") && !std::getenv("NEXO_TEST_UPGRADE")))return nullptr;
        fixed.stun_server_host="127.0.0.1";
        fixed.stun_server_port=static_cast<uint16_t>(port);
    }
    return juice_create(&fixed);
}
static int localGateway(juice_agent_t *agent,const char *sdp){
    const char *port=std::getenv("NEXO_TEST_LOOPBACK_PORT");
    if(!port || !sdp)return JUICE_ERR_INVALID;
    const auto n=std::atoi(port);
    if(n<1024 || n>65535)return JUICE_ERR_INVALID;
    std::string description=sdp;
    const auto first=description.find("a=candidate:");
    if(first!=std::string::npos){
        auto mapped=std::getenv("NEXO_TEST_MAPPED");
        // Forward only the actual public candidate from the invitation.
        // Discard all host candidates so a LAN shortcut cannot mask failure.
        if(mapped && description.find(" 8.8.8.8 "+std::to_string(n)+" typ srflx\r")==std::string::npos &&
           description.find(" 8.8.8.8 "+std::to_string(n)+" typ srflx raddr")==std::string::npos)
            return JUICE_ERR_INVALID;
        description.resize(first);
        description+="a=candidate:1 1 UDP 2130706431 127.0.0.1 "+std::to_string(n)+
                     (mapped?" typ srflx raddr 0.0.0.0 rport 0":" typ host");
        description+="\r\na=end-of-candidates\r\na=ice-options:ice2\r\n";
    }
    return juice_set_remote_description(agent,description.c_str());
}
static int localHint(juice_agent_t *agent,const char *sdp){
    // A private-room upgrade carries the candidate in DTLS, not in the
    // invitation. Route only genuine loopback candidates via our UDP pair.
    if(std::getenv("NEXO_TEST_UDP_PAIR")){
        const char *port=std::getenv("NEXO_TEST_LOOPBACK_PORT");
        const int n=port?std::atoi(port):0;
        if(n<1024 || n>65535 || !sdp || std::strstr(sdp,"a=candidate:aux ")!=sdp ||
           !std::strstr(sdp," 127.0.0.1 ") || !std::strstr(sdp," typ srflx "))return JUICE_ERR_INVALID;
        auto candidate="a=candidate:aux 1 UDP 1694498815 127.0.0.1 "+std::to_string(n)+" typ srflx raddr 0.0.0.0 rport 0";
        return juice_add_remote_candidate(agent,candidate.c_str());
    }
    if(std::getenv("NEXO_TEST_TURN") && sdp && std::strstr(sdp,"a=candidate:aux ")==sdp &&
       std::strstr(sdp," 127.0.0.1 "))return juice_add_remote_candidate(agent,sdp);
    if(!sdp || !std::getenv("NEXO_TEST_UPGRADE"))return JUICE_ERR_INVALID;
    const char *port=std::getenv("NEXO_TEST_LOOPBACK_PORT");
    int n=port?std::atoi(port):0;
    if(n<1024 || n>65535 || std::string(sdp).find(" 8.8.8.8 "+std::to_string(n)+" typ srflx")==std::string::npos)
        return JUICE_ERR_INVALID;
    auto candidate="a=candidate:guest 1 UDP 1694498815 127.0.0.1 "+std::to_string(n)+" typ srflx raddr 0.0.0.0 rport 0";
    return juice_add_remote_candidate(agent,candidate.c_str());
}
// The standalone executable tears down Winsock and exits immediately after
// each case. Wait for its own asynchronous ICE and WinHTTP cleanup first.
// A regular lobby change in the game never waits on worker teardown.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <windows.h>
namespace {
struct FixtureWorkers {
    PTP_CLEANUP_GROUP group=CreateThreadpoolCleanupGroup();
    TP_CALLBACK_ENVIRON env{};
    FixtureWorkers(){
        if(!group)std::abort();
        InitializeThreadpoolEnvironment(&env);
        SetThreadpoolCallbackCleanupGroup(&env,group,nullptr);
    }
    ~FixtureWorkers(){drain();}
    void drain(){
        if(!group)return;
        CloseThreadpoolCleanupGroupMembers(group,FALSE,nullptr);
        DestroyThreadpoolEnvironment(&env);
        CloseThreadpoolCleanupGroup(group);
        group=nullptr;
    }
};
FixtureWorkers workers;
BOOL submitFixtureWorker(PTP_SIMPLE_CALLBACK fn,void *job,PTP_CALLBACK_ENVIRON env){
    if(!workers.group || env)std::abort();
    return TrySubmitThreadpoolCallback(fn,job,&workers.env);
}
}
#define TrySubmitThreadpoolCallback submitFixtureWorker
#define juice_add_remote_candidate localHint
#define juice_create localCreate
#define juice_send localSend
#define juice_set_remote_description localGateway
#include "bo1_p2p.cpp"
#undef juice_send
#undef TrySubmitThreadpoolCallback

namespace NexoLan::Ice {
void testDrainWorkers(){workers.drain();}
unsigned testAgents(){return createdAgents.load();}
unsigned testIncoming(){return unsigned(ingress.path);}
void testTrace(){
    std::lock_guard<std::mutex> guard(routes);
    for(auto &p:peers)if(p){
        const auto &policy=p->paths.policy;
        const auto *leg=p->paths.leg.get();
        std::fprintf(stderr,"selected=%u ready=%d switches=%u eligible=%d confirmed=%d generation=%u agents=%u state=%d",
                     unsigned(policy.active),int(policy.enabled),policy.switches,
                     int(p->paths.eligible),int(p->paths.capable),p->paths.generation,
                     testAgents(),leg?int(leg->state.load()):-1);
        for(const auto &q:policy.q)std::fprintf(stderr," [rtt=%u ok=%u misses=%u turn=%d]",q.rtt,q.success,q.misses,int(q.turn));
        std::fprintf(stderr,"\n");
    }
}
bool testUsingAlternate(Endpoint ep,bool turn){
    std::lock_guard<std::mutex> guard(routes);
    const auto *p=route(ep);
    return p && p->paths.policy.enabled && p->paths.policy.active==Paths::Alternate &&
           p->paths.leg && p->paths.leg->usesTurn()==turn && p->paths.policy.q[Paths::Alternate].last;
}
bool testTurnSettings(){
    Turn::Account good;
    if(!good.parse(L"turn.example.org:3478/123:valid",L"demo",4) ||
       std::strcmp(good.host,"turn.example.org") || std::strcmp(good.user,"123:valid") ||
       std::strcmp(good.password,"demo") || good.port!=3478)return false;
    for(const wchar_t *bad:{L"turn:0/a",L"relay:65536/test",L"server:3478/",L"test..org:12/a",
         L":3478/user",L"turn:443/name\n",L"extra/name:3478/user",L"https://example.com:80/a"}){
        Turn::Account parsed;
        if(parsed.parse(bad,L"test",4))return false;
    }
    for(const char *bad:{"10.0.0.1","127.0.0.1","192.168.2.2","224.0.0.1","169.254.169.254","100.64.1.2"}){
        Turn::Candidate c{};c.port=3478;
        if(InetPtonA(AF_INET,bad,&c.ip)!=1 || c.valid())return false;
    }
    return true;
}
// Use the same packet code as the game without a socket or a test-only
// encryption path. A service uid and a connection are not proof of entry.
bool testBridgePackets(){
    if(!testTurnSettings())return false;
    Bridge::Lobby lobby;
    Bridge::Peer guest,host;
    auto server=std::make_shared<Bridge::Pipe>(),client=std::make_shared<Bridge::Pipe>();
    lobby.owner.pipe=server;guest.pipe=client;
    server->online=true;client->online=true;
    Secret root{},binding{};
    if(!randomBytes(root.data(),32) || !randomBytes(binding.data(),32) ||
       !randomBytes(guest.nonce.data(),16) || !lobby.issue(root) ||
       !guest.keys.setup(binding,false) || !Bridge::derive(root,"knock",guest.hello))return false;
    auto take=[](Bridge::Pipe &pipe,const char *sender,Bridge::Message &m){
        if(pipe.out.empty())return false;
        m=std::move(pipe.out.front());pipe.out.pop_front();
        pipe.outgoing-=m.body.size();m.uid=sender;
        return true;
    };
    unsigned delivered=0;
    auto receive=[&](Byte kind,const Byte *data,unsigned n){
        delivered+=kind==Bridge::Record && n==maxWire && data[0]==42 && data[n-1]==91?1:100;
    };
    Bridge::Message m{};
    Bridge::Token nonce{},answer{},other{};
    guest.tick(false);
    if(!take(*client,"guest",m) || !lobby.request(m,nonce,answer) || nonce!=guest.nonce ||
       answer!=Bridge::zero || lobby.verify(nonce,m.uid,answer,binding))return false;
    if(!take(*server,"host",m))return false;
    guest.read(m,receive);
    if(guest.ready || guest.proof==Bridge::zero)return false;
    guest.tick(false);
    if(!take(*client,"guest",m) || !lobby.request(m,nonce,answer) ||
       !lobby.verify(nonce,m.uid,answer,binding) ||
       !lobby.cookie(nonce,"other",uint32_t(GetTickCount64()/12000),other) || other==answer ||
       !host.accept(lobby,binding,"guest",answer))return false;
    if(!randomBytes(root.data(),32) || !lobby.issue(root) || lobby.request(m,nonce,answer))return false;
    if(!host.send(Bridge::Confirm) || !take(*server,"host",m))return false;
    auto tampered=m;tampered.body.back()^=1;
    guest.read(tampered,receive);
    if(guest.ready || guest.seen || delivered)return false;
    guest.read(m,receive);
    if(!guest.ready || guest.uid!="host")return false;
    Bridge::Bytes payload(maxWire,42);payload.back()=91;
    if(host.send(Bridge::Record,payload.data(),maxWire+1) ||
       !host.send(Bridge::Record,payload.data(),maxWire) || !take(*server,"new-host",m))return false;
    tampered=m;tampered.body[Bridge::tagSize+12]^=1;
    guest.read(tampered,receive);host.read(m,receive);
    if(delivered || guest.uid!="host")return false;
    guest.read(m,receive);m.uid="stale";guest.read(m,receive);
    if(delivered!=1 || guest.uid!="new-host")return false;
    Byte wire[Bridge::probeSize]{};
    if(!host.probe(wire))return false;
    guest.hear(wire,100);guest.hear(wire,200);host.hear(wire,300);
    if(guest.heard!=100 || host.heard)return false;
    if(!guest.healthy(1149) || guest.healthy(1150) || !host.probe(wire))return false;
    guest.hear(wire,1200);guest.hear(wire,1300);
    if(guest.healthy(1300) || !host.probe(wire))return false;
    guest.hear(wire,1500);
    if(!guest.healthy(1500))return false;
    // A paused socket must release space for current packets before
    // checking its byte cap, and discard old inbound data after a stall.
    if(!host.send(Bridge::Pulse))return false;
    server->out.front().time-=Bridge::sendAge;
    if(!host.send(Bridge::Pulse) || server->out.size()!=1 || !take(*server,"host",m))return false;
    m.time-=Bridge::receiveAge;
    server->incoming=m.body.size();server->in.push_back(std::move(m));
    if(server->take(false,m) || server->incoming || server->outgoing)return false;
    for(int i=0;i<32;++i)host.send(Bridge::Record,payload.data(),maxWire);
    if(server->out.empty() || server->outgoing>4*Bridge::maxBatch ||
       host.send(Bridge::Record,payload.data(),maxWire))return false;
    server->cancel();
    return !host.send(Bridge::Pulse);
}
bool testRouterLease(){
    const auto *port=std::getenv("NEXO_TEST_LEASE_PORT");
    int external=port?std::atoi(port):0;
    if(external<1024 || external>65535 || shared.mode!=AddressMode::RouterOnly || !sharedHost())return false;
    char sdp[JUICE_MAX_SDP_STRING_LEN]{};
    Wipe clean{sdp,sizeof sdp};
    if(juice_get_local_description(shared.listener->agent,sdp,sizeof sdp)!=JUICE_ERR_SUCCESS)return false;
    auto first=std::strstr(sdp,"a=candidate:");
    unsigned local=0;
    if(!first || sscanf_s(first,"a=candidate:%*s 1 UDP %*u %*s %u",&local)!=1 || local<1024 || local>65535)return false;
    auto &owner=shared.mapping;
    owner.started=true;
    owner.job=std::make_shared<RoomPort::Lease>();
    owner.job->mapped={htonl(0x08080808),unsigned(external)};
    owner.job->expires=GetTickCount64()+120000;
    owner.job->state=PortState::Temporary;
    // A lost lease must invalidate the old URL before another lookup. The
    // next link can still use the original listener without a lobby restart.
    if(!roomCode() || !publicRoute() || refreshRoomRoute())return false;
    auto old=owner.job;
    old->expires=0;
    if(roomCode() || publicRoute() || !refreshRoomRoute() || !old->closing() || !sharedHost() ||
       shared.issued || shared.link[0] || shared.triedDiscovery || shared.discovery)return false;
    owner.started=true;
    owner.job=std::make_shared<RoomPort::Lease>();
    owner.job->mapped=old->mapped;
    owner.job->expires=GetTickCount64()+120000;
    owner.job->state=PortState::Temporary;
    std::printf("LISTENER %u\n",local);std::fflush(stdout);
    return true;
}
}
