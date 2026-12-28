// Run with validate_secure_lan.py. Uses checkPending's two live in-memory
// DTLS endpoints, synthetic players only, no network adapters or game data.
template<class Transfer> void checkCards(Transfer transfer){
    namespace P=Cards::Protocol;
    const Cards::Wire first{1,0,21},second{1,0,22},third{1,0,23},edited{1,0,24};
    Cards::Wire out{};
    Cards::publishLocal(0,first);
    Cards::publishLocal(1,second);
    Cards::publishRank(0,49,15);
    Cards::publishRank(1,1,0);
    int rank=-1,prestige=-1;
    require(Cards::rosterRank(0,-1,rank,prestige) && rank==49 && prestige==15 &&
            Cards::rosterRank(1,-1,rank,prestige) && rank==1 && prestige==0,
            "local ranks separated");
    secureStop();
    state.store(SecureState::Ready);
    server=true;
    Lobby::side.store(Lobby::Side::Host);
    RoomInfo room{};
    room.inLobby=true;
    room.server.players=4;
    for(int i=0;i<4;++i)strcpy_s(room.players[i].name,"Same name");
    Cards::Bindings bindings{};
    bindings[0].local=0;
    bindings[1].local=1;
    Lobby::last.server.players=2;
    for(int i=0;i<2;++i){
        peers[i]=std::make_shared<Peer>();
        peers[i]->direct=true;
        peers[i]->remote=bindings[2+i].remote={0x0a000002u,3074u+unsigned(i)};
        Lobby::visitors[2+i].endpoint=bindings[2+i].remote;
        Lobby::visitors[2+i].present=true;
    }
    Cards::hostRoster(room,bindings);
    require(Cards::lookup(0,out) && out==first && Cards::lookup(1,out) && out==second &&
            !Cards::lookup(2,out),"local cards published before connection and retained");
    auto &channel=peers[0]->cards;
    P::Receiver reader{};
    P::Catalog remote{};
    P::Picture mine{1,third,37,4};
    uint32_t now=1000;
    RoomPacket original{},pkt{};
    require(channel.next(catalog,now,original),"first directory");
    transfer(true,original);
    reader.receive(original.data(),remote,now);
    require(reader.own==2 && remote.matches(&room),"owner assigned by endpoint including port");
    require(reader.next(remote,mine,now,pkt),"initial card upload");
    transfer(false,pkt);
    P::Channel observer{};
    observer.viewing=true;observer.inspected=now;
    observer.receive(pkt.data(),catalog,now,cardSerial);
    require(!observer.uploaded.id,"observer cannot claim a row");
    auto broken=pkt;
    broken[24+Cards::Wire{}.size()]=51;
    channel.receive(broken.data(),catalog,now,cardSerial);
    require(!channel.uploaded.id,"reject invalid level");
    broken=pkt;
    broken[25+Cards::Wire{}.size()]=16;
    channel.receive(broken.data(),catalog,now,cardSerial);
    require(!channel.uploaded.id,"reject invalid prestige");
    broken=pkt;
    broken[24]=2;
    channel.receive(broken.data(),catalog,now,cardSerial);
    require(!channel.uploaded.id,"invalid card rejected");
    channel.receive(pkt.data(),catalog,now,cardSerial);
    Cards::hostRoster(room,bindings);
    require(Cards::lookup(2,out) && out==third && !Cards::lookup(3,out),"upload isolated by channel");
    require(Cards::rosterRank(-1,2,rank,prestige) && rank==36 && prestige==4,"remote native rank");
    Lobby::visitors[2].present=false;
    require(!Cards::rosterRank(-1,2,rank,prestige) && rank==-1 && prestige==-1,"compaction resets stale rank");
    require(!Cards::lookup(2,out),"one-frame roster compaction cannot swap cards");
    Lobby::visitors[2].present=true;
    bool lost=false;
    auto settle=[&](){
        unsigned records=0;
        for(int step=0;step<50;++step){
            now+=100;
            if(channel.next(catalog,now,pkt)){
                ++records;
                if(!lost && pkt[10]==P::Byte(P::image)){lost=true;continue;}
                transfer(true,pkt);
                reader.receive(pkt.data(),remote,now);
            }
            if(reader.next(remote,mine,now,pkt)){
                ++records;
                transfer(false,pkt);
                channel.receive(pkt.data(),catalog,now,cardSerial);
                Cards::hostRoster(room,bindings);
            }
        }
        require(records<16 && !reader.missing && remote.matches(&room) &&
                !channel.next(catalog,now+10000,pkt) && !reader.next(remote,mine,now+10000,pkt),
                "converges without periodic card traffic");
    };
    settle();
    require(lost && remote.get(0,out) && out==first && remote.get(1,out) && out==second &&
            remote.get(2,out) && out==third && !remote.get(3,out),"missing card recovered");
    require(remote.rows[0].picture.level==50 && remote.rows[1].picture.level==2 &&
            remote.rows[2].picture.level==37 && remote.rows[2].picture.prestige==4,"matched ranks after loss");
    mine={2,third,38,5};
    settle();
    require(remote.rows[2].picture.level==38 && remote.rows[2].picture.prestige==5,"rank only revision");
    mine={3,edited};
    settle();
    require(remote.get(2,out) && out==edited,"live profile edits");
    Lobby::reset();
    ownsChannel=true;
    room.inLobby=false;
    bindings[0].slot=6;bindings[1].slot=4;bindings[2].slot=8;bindings[3].slot=0;
    Cards::hostRoster(room,bindings);
    settle();
    reader.receive(original.data(),remote,now);
    require(remote.game && remote.rows[2].slot==8 && Cards::lookupGame(8,out) && out==edited &&
            !Cards::lookupGame(0,out) && Cards::lookupGame(6,out) && out==first,
            "native slot mapping and older lobby directory rejected");
    releasePeer(peers[0]);
    require(!Cards::lookupGame(8,out),"release clears the guest card immediately");
    peers[0]=std::make_shared<Peer>();
    peers[0]->direct=true;peers[0]->remote=bindings[2].remote;
    Cards::hostRoster(room,bindings);
    require(!Cards::lookupGame(8,out),"reused address cannot inherit a card");
    ownsChannel=false;
    secureStop();
    Cards::clearLocal(0);Cards::clearLocal(1);
    std::puts("PASS MP card DTLS transfer, ownership, loss recovery, edits, native slots and disconnect");
}
