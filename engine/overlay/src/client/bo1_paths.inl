// Both transports carry the same authenticated session, invitation and seat.
// Primary = original ICE, Alternate = independently negotiated UDP ICE,
// Web = paced, sealed itty.ws envelopes. Paths are chosen per peer, not room.
namespace {
using Paths::Path;
using Paths::Time;
constexpr Byte checkMagic[8]={'N','X','P','A','T','H',2,0};
bool isCheck(const Byte *plain,unsigned n){
    return n==Paths::plainSize && !std::memcmp(plain,checkMagic,sizeof checkMagic);
}
bool LinkIce::flush(uint32_t now){
    if(paced.empty())return true;
    if(!paths.leg || !paths.leg->connected()){paced.clear();return false;}
    return paced.drain(upload,now,[&](const Byte *wire,unsigned n){
        return juice_send(paths.leg->agent,reinterpret_cast<const char*>(wire),n)==JUICE_ERR_SUCCESS;
    });
}
bool LinkIce::sendOn(Path path,const Byte *data,unsigned length,uint32_t sequence,bool control){
    if(relayOnly && path!=Paths::Web)return false;
    if(path==Paths::Web){
        if(!bridge || !bridge->send(control?Bridge::Signal:Bridge::Record,data,length))return false;
    }else{
        auto *out=path==Paths::Primary && direct()?agent:
                  path==Paths::Alternate && paths.leg && paths.leg->connected()?paths.leg->agent:nullptr;
        if(!out)return false;
        if(control){
            if(length!=Paths::wireSize)return false;
            Byte packet[3+Paths::wireSize]={0x90,'N',3};
            std::memcpy(packet+3,data,length);
            return juice_send(out,reinterpret_cast<const char*>(packet),sizeof packet)==JUICE_ERR_SUCCESS;
        }
        const bool pace=localHost && path==Paths::Alternate && established && Dtls::isProtected(data,length);
        const uint32_t now=pace?uint32_t(Bridge::clockMs()):0;
        // Reserve the entire record before enqueueing any fragment. On
        // congestion the caller can still choose the established backup.
        if(pace && (!flush(now) || !paced.fits((length+fragment-1)/fragment)))return false;
        Byte frame[header+fragment]={0x90,'N',1,0,Byte(length>>8),Byte(length)};
        putRoomInt(frame+6,sequence);
        for(unsigned i=0;i<length;i+=fragment){
            const auto size=(std::min)(length-i,fragment);
            frame[3]=Byte(i/fragment);
            std::memcpy(frame+header,data+i,size);
            if(pace){
                if(!paced.push(now,frame,header+size))return false;
            }else if(juice_send(out,reinterpret_cast<const char*>(frame),header+size)!=JUICE_ERR_SUCCESS)return false;
        }
        if(pace && !flush(now))return false;
    }
    if(!control && paths.created && length>=13 && Dtls::isProtected(data,length))
        paths.policy.q[path].sent(getRoomInt(data+length-4),Bridge::clockMs());
    return true;
}
bool LinkIce::transmit(const Byte *data,unsigned length){
    const auto seq=++serial;
    if(relayOnly)return sendOn(Paths::Web,data,length,seq,false);
    auto &policy=paths.policy;
    if(!policy.enabled){
        if(bridge && bridge->wantsRelay(direct()) && sendOn(Paths::Web,data,length,seq,false))return true;
        return sendOn(Paths::Primary,data,length,seq,false) ||
               (bridge && sendOn(Paths::Web,data,length,seq,false));
    }
    const auto now=Bridge::clockMs();
    auto backup=policy.protect(now);
    if(backup!=Paths::None)rescue(now);
    if(sendOn(policy.active,data,length,seq,false)){
        if(backup!=Paths::None)sendOn(backup,data,length,seq,false);
        else if(length>=13 && length<=sizeof paths.recent[0].wire && Dtls::isProtected(data,length)){
            auto &r=paths.recent[(paths.head+paths.used)%std::size(paths.recent)];
            if(paths.used==std::size(paths.recent))paths.head=(paths.head+1)%std::size(paths.recent);
            else ++paths.used;
            r.size=length;r.path=policy.active;r.serial=seq;r.sent=now;
            std::memcpy(r.wire,data,length);
        }
        return true;
    }
    backup=policy.best(now,policy.active);
    if(backup!=Paths::None && sendOn(backup,data,length,seq,false))return true;
    // During an outage the last confirmed fallback might itself be reconnecting.
    for(auto p:{Paths::Primary,Paths::Web,Paths::Alternate})
        if(p!=policy.active && p!=backup && (p!=Paths::Alternate || policy.q[p].last) &&
           sendOn(p,data,length,seq,false))return true;
    return false;
}
void LinkIce::rescue(Time now){
    if(!paths.used)return;
    auto &policy=paths.policy;
    const auto backup=policy.protect(now);
    // Send in original order *before* any new inputs on the backup. A
    // confirmed receipt covers all older input. Expire even unconfirmed
    // frames promptly, and never put a rescued frame back in this window.
    while(paths.used){
        auto &r=paths.recent[paths.head];
        if(now-r.sent<=(paths.used==1?135u:110u) && policy.q[r.path].delivery<r.sent){
            auto next=policy.active!=r.path?policy.active:backup;
            if(next==Paths::None || next==r.path || !policy.available[next] ||
               !policy.q[next].warm(now,next))break;
            // Retain the original DTLS record number for replay suppression.
            sendOn(next,r.wire,r.size,r.serial,false);
        }
        paths.head=(paths.head+1)%std::size(paths.recent);
        --paths.used;
    }
}
void LinkIce::startLeg(Time now,unsigned number){
    if(!number || number<=paths.generation || now<paths.attempt)return;
    // The old leg is only replaced after the controller has moved off it.
    if(paths.policy.active==Paths::Alternate)return;
    paths.attempt=now+12000;
    paths.generation=number;
    paced.clear();paths.routeKnown=false;
    Turn::Leg::stop(paths.leg);
    paths.policy.q[Paths::Alternate]={};
    paths.policy.available[Paths::Alternate]=false;
    paths.leg=std::make_unique<Turn::Leg>();
    paths.leg->owner=this;
    paths.leg->deliver=[](void *p,const Byte *data,size_t n){
        static_cast<LinkIce*>(p)->packet(data,n,Paths::Alternate);
    };
    if(!paths.leg->start(hosting,paths.key,number,paths.account.get())){
        Turn::Leg::stop(paths.leg);
    }
    paths.inspect=0;
}
// Versioned, fixed size, encrypted with the current J-PAKE/DTLS association.
// No ICE passwords, server credentials or invitation contents travel here.
// Reply on the same path only. Never redirect or retry a failed probe.
void LinkIce::signal(Path path,bool reply,Paths::ID id,Time now,Dtls &tls){
    Byte msg[Paths::plainSize]{};
    std::memcpy(msg,checkMagic,sizeof checkMagic);
    msg[8]=reply?2:1;msg[9]=Byte(hosting);msg[10]=Byte(path);
    msg[11]=Byte(paths.account && paths.account->available());
    putRoomInt(msg+12,id);
    if(paths.leg){
        putRoomInt(msg+16,paths.generation);
        auto c=paths.leg->advertisement(now);
        if(c.port){
            msg[20]=c.relay?2:1;
            std::memcpy(msg+21,&c.ip,4);
            msg[25]=Byte(c.port>>8);msg[26]=Byte(c.port);
        }
    }
    for(unsigned k=0;k<Paths::count;++k){
        auto &s=paths.policy.q[k];
        if(s.lastReceived && now-s.lastData<1000)putRoomInt(msg+28+k*4,s.lastReceived);
    }
    struct Out {LinkIce *link;Path path;} dst{this,path};
    tls.writeProbe(msg,sizeof msg,[](void *ctx,const Byte *wire,size_t length){
        auto &d=*static_cast<Out*>(ctx);
        if(length==Paths::wireSize)d.link->sendOn(d.path,wire,unsigned(length),0,true);
        return true;
    },&dst);
}
bool LinkIce::readSignal(Path path,const Byte *plain,Time arrived,Time now,Dtls &tls){
    if((plain[8]!=1 && plain[8]!=2) || plain[9]!=Byte(!hosting) || plain[10]!=path ||
       plain[11]>1 || plain[20]>2 || plain[27] || getRoomInt(plain+40) || getRoomInt(plain+44))return false;
    const auto id=getRoomInt(plain+12);
    auto &policy=paths.policy;
    auto &s=policy.q[path];
    if(!id)return false;
    if(plain[8]==2){
        // The worker timestamps receipt before the game polls its queue.
        // Don't bill a slow frame to this path or extend a delayed reply.
        if(!s.pong(id,arrived))return false;
        policy.answered(path);
        // Let the next service pass evaluate a newly proven candidate.
        // Preserve the pause detector and all individual send deadlines.
        if(path!=policy.active && paths.next>now)paths.next=now;
    }else{
        if(now<s.replyDue)return false;
        s.replyDue=now+25;
    }
    paths.capable=true;
    paths.remoteTurn=plain[11]!=0;
    for(unsigned k=0;k<Paths::count;++k)policy.q[k].ack(getRoomInt(plain+28+k*4),arrived);
    const auto generation=getRoomInt(plain+16);
    if(!hosting && generation>paths.generation && (!paths.account || paths.account->loaded))
        startLeg(now,generation);
    if(plain[20] && generation==paths.generation && paths.leg){
        Turn::Candidate c;
        c.relay=plain[20]==2;
        c.port=unsigned(plain[25])*256+plain[26];
        std::memcpy(&c.ip,plain+21,4);
        paths.leg->accept(c);
    }
    if(plain[8]==1)signal(path,true,id,now,tls);
    return plain[8]==2;
}
void LinkIce::updatePaths(Time now,Dtls &tls){
    if(!paced.empty())flush(uint32_t(now));
    if(relayOnly || !paths.created || now<paths.next)return;
    auto &policy=paths.policy;
    if(paths.next && now-paths.next>=230)policy.resume(now);
    paths.next=now+10;
    auto &leg=paths.leg;
    const bool web=bridge && bridge->ready && bridge->pipe->online;
    const bool udp=direct();
    const bool alternate=leg && leg->connected();
    const bool configured=paths.remoteTurn || (paths.account && paths.account->available());
    const bool need=(!udp || (policy.enabled && policy.active==Paths::Web) || configured);
    if(hosting && paths.capable && need && (!paths.account || paths.account->loaded) &&
       policy.active!=Paths::Alternate && now>=paths.attempt){
        bool restart=!leg;
        if(leg && now-leg->started>=12000){
            const auto &s=policy.q[Paths::Alternate];
            restart=(!alternate || !s.last || now-s.verified()>5000);
        }
        if(restart){
            startLeg(now,paths.generation+1);
            paths.attempt=now+(std::min)(180000u,15000u<<((std::min)(paths.failures,4u)));
            if(paths.failures<4)++paths.failures;
        }
    }
    if(alternate && leg && now>=paths.inspect){
        policy.q[Paths::Alternate].turn=leg->usesTurn(&paths.routeKnown);
        paths.inspect=now+1500;
    }
    for(unsigned i=0;i<Paths::count;++i){
        const auto path=Path(i);
        const bool on=path==Paths::Primary?udp:path==Paths::Alternate?(leg && leg->connected()):web;
        auto &s=policy.q[i];
        if(on!=policy.available[i]){
            policy.available[i]=on;
            s={};
            if(on && path==Paths::Alternate){s.turn=leg->usesTurn(&paths.routeKnown);paths.inspect=now+1500;}
        }
        if(!on)continue;
        s.expire(now);
        if(s.next<=now){
            auto &id=paths.nextId[i];
            if(!++id)++id;
            // Old builds ignore the new outer marker. Stop frequent probes
            // for legacy peers without interfering with their original path.
            const bool legacy=!paths.capable && now-paths.created>3000;
            s.ping(id,now,legacy?10000u:policy.interval(path,now));
            signal(path,false,id,now,tls);
        }
    }
    if(!policy.enabled){
        const Path first=policy.initial(now);
        if(first==Paths::None)return;
        policy.select(first,now);policy.enabled=true;
    }
    if(policy.q[Paths::Alternate].warm(now,Paths::Alternate))paths.failures=0;
    policy.evaluate(now);
    rescue(now);
}
} // namespace

// The caller holds the DTLS owner mutex. In this direction the only further
// locks are routes and individual short queues. ICE callbacks never call TLS.
void servicePaths(Endpoint remote,Dtls &tls){
    std::lock_guard<std::mutex> guard(routes);
    if(auto p=route(remote);p && p->established && p->paths.created)
        p->updatePaths(Bridge::clockMs(),tls);
}
Delivery verifiedRecord(Endpoint remote,const Byte *wire,unsigned size,const Byte *plain,unsigned n,Dtls &tls){
    const auto rx=ingress;
    ingress={};
    const bool signal=isCheck(plain,n);
    const auto fallback=signal || rx.control?Delivery::Discard:Delivery::Payload;
    if(!(rx.peer==remote) || rx.wire!=wire || rx.length!=size || rx.path==Paths::None)return fallback;
    if(rx.control!=signal)return Delivery::Discard;
    const auto now=Bridge::clockMs();
    if(now<rx.received)return fallback;
    const auto age=now-rx.received;
    std::lock_guard<std::mutex> guard(routes);
    if(auto p=route(remote);p && p->established && p->paths.created){
        // Only local queue time counts here, regardless of Internet RTT.
        // The caller has already authenticated this datagram. Do not mark
        // an old command as fresh activity after a load or a long frame.
        if(!signal){
            p->queuedMax=(std::max)(p->queuedMax,age);
            if(age>=Bridge::receiveAge && Paths::staleInput(plain,n,age,Bridge::receiveAge,
                    sharedHost(),gameTransportOwned(),roomHeader(plain,n,zombies))){
                ++p->expiredInputs;
                return Delivery::Discard;
            }
        }
        if(age>1000)return fallback;
        if(signal)return p->readSignal(rx.path,plain,rx.received,now,tls)?Delivery::Heartbeat:Delivery::Discard;
        else if(size>=13 && Dtls::isProtected(wire,size)){
            auto &s=p->paths.policy.q[rx.path];
            s.received(getRoomInt(wire+size-4),rx.received);
        }
    }
    return fallback;
}
