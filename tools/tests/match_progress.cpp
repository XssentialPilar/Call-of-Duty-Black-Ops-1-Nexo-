#include "../../engine/overlay/src/ui/bo1_match_progress.h"
#include <cassert>
#include <cstdio>
#ifdef NDEBUG
#error Run with assertions enabled
#endif

using namespace bo1pad::records;
struct Stats {unsigned sessions,bestScore,kills,assists,deaths;};
struct Client {
    struct {
        bool valid;
        int messageNum,serverTime,numClients,parseClientsNum;
        struct {int clientNum,pm_type;} ps;
    } snap;
    int parseClientsNum;
    struct {
        int clientIndex;
        struct {int score,kills,assists,deaths;} score;
    } parseClients[2048];
};

int main(){
    assert(sourceFor(true,false,false,false,false,true,true,true)==Source::Local);
    // No record in menus, campaign, remote third-party servers or Theater.
    assert(sourceFor(false,false,true,true,true,true,true,true)==Source::None);
    assert(sourceFor(true,false,false,false,false,true,true,false)==Source::None);
    assert(sourceFor(true,false,false,false,false,false,false,true)==Source::None);
    assert(sourceFor(true,false,false,false,false,true,false,true)==Source::None);
    assert(sourceFor(true,true,true,true,true,true,true,true)==Source::None);
    assert(sourceFor(true,false,false,true,false,true,true,true)==Source::None);
    assert(sourceFor(true,false,false,true,true,false,false,false)==Source::Network);
    assert(sourceFor(true,false,true,true,true,true,true,true)==Source::Split);

    EarnedScore points;
    assert(points.advance(200)==0);  // Do not pay the scoreboard on reconnect.
    assert(points.advance(275)==75);
    assert(points.advance(275)==0 && points.advance(-2)==0 && points.advance(250)==0);
    assert(points.advance(300)==25);
    assert(points.advance(999999)==0 && points.advance(999999)==0);
    Match m{};
    m.bind(Source::Split,0x30);
    assert(!m.changed(Source::Split,0x31) && !m.changed(Source::None,0));
    assert(m.changed(Source::Split,0x41) && m.changed(Source::Network,0x30));
    Client c{};
    c.snap={true,25,3000,2,2047,{1,0}};
    c.parseClientsNum=2049;
    c.parseClients[2047]={1,{700,10,5,4}};
    c.parseClients[0]={3,{320,4,3,2}};
    Stats base{4,400,7,1,2},p=base,guest{};
    assert(!m.sample(0,3,c,base,p)); // viewing someone else
    assert(m.sample(1,1,c,Stats{},guest));
    assert(guest.sessions==1 && guest.kills==10 && m.earned==0);
    c.snap.ps={3,0};
    assert(m.sample(0,3,c,base,p));
    assert(p.sessions==5 && p.bestScore==400 && p.kills==11 && p.assists==4 && p.deaths==4);
    assert(!m.sample(0,3,c,base,p));
    // The camera follows the winner. Only our own final row counts.
    c.snap.messageNum++;
    c.snap.ps={1,5};
    c.parseClients[0]={3,{520,5,4,2}};
    assert(!m.sample(0,1,c,base,p));
    assert(m.sample(0,3,c,base,p));
    assert(m.earned==200); // Guest row and spectator camera never determine the award.
    assert(!m.sample(0,3,c,base,p) && m.earned==0);
    c.snap.messageNum++;
    --c.snap.serverTime;
    c.parseClients[0].score.score=800;
    assert(!m.sample(0,3,c,base,p) && m.earned==0);
    ++c.snap.serverTime;
    assert(p.sessions==5 && p.kills==12 && p.assists==5 && p.bestScore==520);
    assert(guest.kills==10);
    c.snap.messageNum++;
    c.parseClients[0]={3,{0,0,-1,0}};
    assert(!m.sample(0,3,c,base,p)); // scoreboard reset
    c.parseClients[0]={3,{999,99,99,99}};
    c.snap.messageNum++;
    c.parseClientsNum=4095;
    assert(!m.sample(0,3,c,base,p)); // overwritten ring
    c.parseClientsNum=2048;
    assert(!m.sample(0,3,c,base,p)); // incomplete row set
    c.parseClientsNum=2049;
    c.snap.valid=false;
    assert(!m.sample(0,3,c,base,p));
    assert(p.kills==12 && p.sessions==5 && p.bestScore==520);
    m={};m.bind(Source::Local,0x40);
    c.snap.valid=true;
    c.snap.ps={3,0};
    c.parseClients[0]={3,{150,1,3,0}};
    base=p;
    base.assists=p.assists=0xfffffffeu;
    assert(m.sample(0,3,c,base,p));
    assert(m.earned==0);
    assert(p.kills==13 && p.sessions==6 && p.bestScore==520 && p.assists==0xffffffffu);
    m={};m.bind(Source::Network,0x50);
    c.snap.messageNum=0x7fffffff;
    c.parseClients[2047].clientIndex=3; // two claims for the same seat
    p={};
    assert(!m.sample(0,3,c,Stats{},p) && !p.sessions);
    c.parseClients[2047].clientIndex=1;
    assert(m.sample(0,3,c,Stats{},p));
    c.snap.messageNum=0; // wrap
    c.parseClients[0].score.score=350;
    assert(m.sample(0,3,c,Stats{},p) && m.earned==200);
    c.snap.serverTime+=100;
    c.parseClients[0].score.score=400;
    assert(!m.sample(0,3,c,Stats{},p) && !m.earned); // repeated packet
    c.snap.messageNum=0x7ffffffe;
    assert(!m.sample(0,3,c,Stats{},p) && !m.earned); // stale packet
    c.snap.messageNum=1;
    c.parseClients[0].score.assists=1024;
    assert(!m.sample(0,3,c,Stats{},p) && p.bestScore==350);
    c.parseClients[0].score.assists=1;
    c.parseClients[0].score.kills=1024;
    c.parseClients[0].score.score=60000;
#ifdef KISAK_SP
    assert(m.sample(0,3,c,Stats{},p) && p.kills==1024 && p.bestScore==60000);
#else
    assert(!m.sample(0,3,c,Stats{},p) && p.bestScore==350);
#endif
    puts("PASS unique seat, message order, wrap and mode-specific network widths");
    puts("PASS local/network/split, exclusions, map rotation, seat ownership, final scores, snapshot ring");
}
