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
    assert(guest.sessions==1 && guest.kills==10);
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
    assert(p.kills==13 && p.sessions==6 && p.bestScore==520 && p.assists==0xffffffffu);
    puts("PASS local/network/split, exclusions, map rotation, seat ownership, final scores, snapshot ring");
}
