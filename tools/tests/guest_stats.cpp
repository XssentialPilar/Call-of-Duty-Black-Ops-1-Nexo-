#include "../../engine/overlay/src/live/bo1_guest_stats.h"
#include <cassert>
#include <cstdio>

int main(){
    using namespace GuestStats;
    Recipient target{3,23001,981};
    assert(target.matches(3,23001,981));
    assert(!target.matches(2,23001,981)); // another local slot
    assert(!target.matches(3,23002,981)); // a different network peer
    assert(!target.matches(3,23001,982)); // reconnect reusing the slot
    assert(!Recipient{}.matches(32,0,0));
    puts("PASS reward owner, qport, reconnect and invalid slot");
    Kind k=Kind::Counter;
    for(auto key:{"PLEVEL","pLeVeL","prestige"})
        assert(classifyPlayerStat(key,k) && k==Kind::Prestige && !mutableReward(k));
    for(auto key:{"MAPpackmask","badhostcount","TIME_STAMP","weekly_timestamp","GAMETYPEBAN",
                  "player_banned","stats_version","LASTSTATSBACKUP","purchased","currencyspent"})
        assert(!classifyPlayerStat(key,k));
    assert(classifyPlayerStat("RankXp",k) && k==Kind::XP);
    assert(classifyPlayerStat("codpoints",k) && k==Kind::CP);
    assert(classifyPlayerStat("headshots",k) && k==Kind::Lifetime);
    Catalog c;
    c.fields={{320,32,Kind::XP},{352,32,Kind::CP},{384,5,Kind::Tier},{389,1,Kind::Pro},
              {390,32,Kind::Counter},{422,8,Kind::Prestige},{430,8,Kind::Rank}};
    assert(c.finish(64));
    auto overlapping=c;
    overlapping.fields.push_back({381,32,Kind::XP});
    assert(!overlapping.finish(64));
    using Buffer=std::array<Byte,64>;
    Buffer a{},b{},normal{},account{};
    write(a.data(),c.fields[1],700);
    write(b.data(),c.fields[0],200);
    write(b.data(),c.fields[1],900);
    write(b.data(),c.fields[2],3);
    std::vector<Byte> buf;
    assert(pack(c,a.data(),b.data(),buf));
    auto seed=[&](){return unpack(c,buf.data(),buf.size(),normal.data(),account.data(),5000,2000);};
    buf[0]^=1;
    assert(!seed() && normal==Buffer{} && account==Buffer{});
    buf[0]^=1;
    assert(!unpack(c,buf.data(),buf.size()-1,normal.data(),account.data(),5000,2000));
    buf.back()|=128;
    assert(!seed() && normal==Buffer{} && account==Buffer{});
    buf.back()&=127;
    assert(seed());
    assert(read(normal.data(),c.fields[1])==700 && read(account.data(),c.fields[0])==200);
    Receiver r{87,0,5000,2000,{}};
    for(auto f:c.fields)r.values.push_back(read(normal.data(),f));
    Change result[maxBatch];unsigned got;
    auto accept=[&](std::string s){return r.accept(c,s.c_str(),account.data(),result,got);};
    Change good[]={{0,200,250},{1,700,720},{2,3,4},{3,0,1}};
    auto validPacket=encode(87,1,good,4);
    assert(!accept(encode(88,1,good,4)) && !accept(encode(87,2,good,4)));
    assert(!accept(validPacket+"0") && !accept(validPacket.substr(1)) && !accept("!"+validPacket.substr(1)));
    auto before=account;
    for(Change bad:std::vector<Change>{{2,3,2},{1,700,2001},{0,200,5001},{6,0,50},{6,0,1},{5,0,1},{4,9,10},{7,0,1},{3,0,2}}){
        Change pair[]={{4,0,1},bad};
        assert(!accept(encode(87,1,pair,2)) && r.seq==0 && before==account);
    }
    assert(accept(validPacket) && got==4 && r.seq==1 && !accept(validPacket));
    for(auto d:good)assert(read(account.data(),c.fields[d.id])==d.to);
    r.seq=0xffffffffu;
    Change one{0,250,251};
    assert(!accept(encode(87,0,&one,1)) && r.seq==0xffffffffu);
    c.fields[4].kind=Kind::Lifetime;r.seq=1;
    Change kill{4,0,3};
    assert(accept(encode(87,2,&kill,1)));
    Change revert{4,3,2};
    assert(!accept(encode(87,3,&revert,1)) && r.seq==2 && read(account.data(),c.fields[4])==3);
    puts("PASS PLEVEL, admin exclusions, immutable rank, padding, sequence limit and lifetime stats");
    puts("PASS guest baseline, session, ordering, caps, atomic batch, tier and Pro");
}
