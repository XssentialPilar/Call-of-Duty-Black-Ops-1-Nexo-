// TURN is an optional second ICE transport, never a server selected by the
// person who sent an invitation. The service login stays on the configured PC.
// An allocation on just one side can serve both peers.
namespace Turn {
using Paths::Time;
struct Account {
    char host[254]{},user[513]{},password[513]{};
    uint16_t port=0;
    std::atomic<bool> loaded{false};
    ~Account(){
        SecureZeroMemory(password,sizeof password);
        SecureZeroMemory(user,sizeof user);
    }
    bool available()const{return loaded.load() && port;}
    // Generic Windows credential. The public field is host:port/username.
    // Do not log it, write it into an invitation, or accept URLs/extra fields.
    bool parse(const wchar_t *id,const wchar_t *secret,size_t chars){
        if(port || !id || !secret || !chars || chars>512 || wcsnlen_s(id,775)>=775)return false;
        const auto colon=std::wcschr(id,L':');
        if(!colon || colon-id<1 || colon-id>253)return false;
        unsigned label=0;
        for(auto p=id;p!=colon;++p){
            if(*p==L'.'){
                if(!label || p[-1]==L'-')return false;
                label=0;
            }else{
                if(*p>127 || (!letterOrDigit(char(*p)) && *p!=L'-') || (*p==L'-' && !label) || ++label>63)return false;
            }
            host[p-id]=char(*p);
        }
        if(!label || colon[-1]==L'-')return false;
        host[colon-id]=0;
        const auto slash=std::wcschr(colon,L'/');
        if(!slash || slash-colon<2 || slash-colon>6 || !slash[1])return false;
        unsigned value=0;
        for(auto p=colon+1;p!=slash;++p){
            if(*p<L'0'||*p>L'9')return false;
            value=value*10+unsigned(*p-L'0');
        }
        if(!value || value>65535)return false;
        size_t n=0;
        for(auto p=slash+1;*p;++p){
            if(*p<33 || *p>126 || n>=512)return false;
            user[n++]=char(*p);
        }
        user[n]=0;
        for(size_t i=0;i<chars;++i){
            if(secret[i]<33 || secret[i]>126)return false;
            password[i]=char(secret[i]);
        }
        password[chars]=0;
        port=uint16_t(value);return true;
    }
#ifndef NEXO_TEST_KEY
    HMODULE module=nullptr;
    static void CALLBACK read(PTP_CALLBACK_INSTANCE instance,void *arg){
        std::unique_ptr<std::shared_ptr<Account>> job(static_cast<std::shared_ptr<Account>*>(arg));
        auto &v=**job;
        FreeLibraryWhenCallbackReturns(instance,v.module);
        PCREDENTIALW entry=nullptr;
        if(CredReadW(L"NEXO-BO1-TURN",CRED_TYPE_GENERIC,0,&entry)){
            if(entry->CredentialBlob && entry->CredentialBlobSize<=1026 && !(entry->CredentialBlobSize%2)){
                const wchar_t *secret=reinterpret_cast<const wchar_t*>(entry->CredentialBlob);
                size_t size=entry->CredentialBlobSize/sizeof(wchar_t);
                if(size && !secret[size-1])--size;
                v.parse(entry->UserName,secret,size);
            }
            if(entry->CredentialBlob)SecureZeroMemory(entry->CredentialBlob,entry->CredentialBlobSize);
            CredFree(entry);
        }
        v.loaded=true;
    }
#endif
    static std::shared_ptr<Account> load(){
        // All callers hold the routing mutex. One credential read per room,
        // with no persistent cache after the last participant has left.
        static std::weak_ptr<Account> cache;
        if(auto saved=cache.lock())return saved;
        auto result=std::make_shared<Account>();
#ifndef NEXO_TEST_KEY
        auto job=std::make_unique<std::shared_ptr<Account>>(result);
        if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                              reinterpret_cast<LPCWSTR>(&read),&result->module))return {};
        if(!TrySubmitThreadpoolCallback(read,job.get(),nullptr)){
            FreeLibrary(result->module);return {};
        }
        job.release();
#else
#ifdef NEXO_FILTER_TEST
        if(const auto service=std::getenv("NEXO_TEST_TURN_PORT")){
            const auto key=std::getenv("NEXO_TEST_TURN_PASSWORD");
            const int n=std::atoi(service);
            if(n>1023 && n<=65535 && key && std::strlen(key)<sizeof result->password){
                strcpy_s(result->host,"127.0.0.1");strcpy_s(result->user,"local-lab");
                strcpy_s(result->password,key);result->port=uint16_t(n);
            }
        }
#endif
        result->loaded=true;
#endif
        cache=result;
        return result;
    }
};
struct Candidate {
    uint32_t ip=0;
    unsigned port=0;
    bool relay=false;
    bool valid()const{
        if(port<1024 || port>65535)return false;
#if defined(NEXO_TEST_KEY) && defined(NEXO_FILTER_TEST)
        if(std::getenv("NEXO_TEST_TURN"))return ip==htonl(INADDR_LOOPBACK);
#endif
        return RoomPort::internetAddress(ip);
    }
    static Candidate parse(const char *sdp){
        Candidate c;
        char address[48]{},kind[12]{};
        if(!sdp || sscanf_s(sdp,"a=candidate:%*s 1 UDP %*u %47s %u typ %11s",
                             address,48u,&c.port,kind,12u)!=3 ||
           InetPtonA(AF_INET,address,&c.ip)!=1 || !c.valid())return {};
        c.relay=!std::strcmp(kind,"relay");
        if(!c.relay && std::strcmp(kind,"srflx") && std::strcmp(kind,"host"))return {};
        return c;
    }
};

// An independent ICE agent on both ends leaves the host's shared MUX port
// intact. Its candidates are exchanged *only* inside the existing DTLS session.
struct Leg {
    using Deliver=void(*)(void *,const Byte *,size_t);
    juice_agent_t *agent=nullptr;
    std::atomic<int> state{JUICE_STATE_DISCONNECTED};
    std::atomic<bool> gathered{false};
    std::mutex gate;
    void *owner=nullptr;
    Deliver deliver=nullptr;
    HMODULE module=nullptr;
    Candidate reflex{},relay{},remote{};
    bool allocated=false;
    Time started=0;
    ~Leg(){if(agent)juice_destroy(agent);}
    bool connected()const{
        const int s=state.load();
        return s==JUICE_STATE_CONNECTED || s==JUICE_STATE_COMPLETED;
    }
    bool start(bool hostSide,const Secret &key,unsigned generation,Account *account){
        started=Bridge::clockMs();
        juice_config_t config{};
        // Switching routes also retires agents during play. Use the reader
        // that stops before closing its socket, as on the primary ICE leg.
        config.concurrency_mode=JUICE_CONCURRENCY_MODE_THREAD;
        juice_turn_server_t server{};
        if(account && account->available()){
            server={account->host,account->user,account->password,account->port};
            config.turn_servers=&server;config.turn_servers_count=1;allocated=true;
        }
        // A reflexive address permits both a one-sided allocation and a
        // second independent hole punch if the original mapping was lost.
        config.stun_server_host="stun.cloudflare.com";config.stun_server_port=3478;
        config.user_ptr=this;
        config.cb_state_changed=[](juice_agent_t*,juice_state_t s,void *u){static_cast<Leg*>(u)->state=s;};
        config.cb_gathering_done=[](juice_agent_t*,void *u){static_cast<Leg*>(u)->gathered=true;};
        config.cb_candidate=[](juice_agent_t*,const char *text,void *u){
            auto &leg=*static_cast<Leg*>(u);
            auto c=Candidate::parse(text);
            if(!c.port)return;
            std::lock_guard<std::mutex> guard(leg.gate);
            auto &field=c.relay?leg.relay:leg.reflex;
            if(!field.port || std::strstr(text," typ srflx"))field=c;
        };
        config.cb_recv=[](juice_agent_t*,const char *buf,size_t n,void *u){
            auto &leg=*static_cast<Leg*>(u);
            std::lock_guard<std::mutex> guard(leg.gate);
            if(leg.owner)leg.deliver(leg.owner,reinterpret_cast<const Byte*>(buf),n);
        };
        agent=juice_create(&config);
        if(!agent)return false;
        char attrs[4][33]{};
        Wipe erase{attrs,sizeof attrs};
        for(unsigned i=0;i<4;++i){
            char label[32]{};
            std::snprintf(label,sizeof label,"poll-%u-%u",generation,i);
            Secret data{};Wipe scrub{data.data(),data.size()};
            if(!Bridge::derive(key,label,data))return false;
            constexpr char digits[]="0123456789abcdef";
            for(unsigned j=0;j<16;++j){
                attrs[i][j*2]=digits[data[j]>>4];attrs[i][j*2+1]=digits[data[j]&15];
            }
        }
        const unsigned local=hostSide?0:2,other=2-local;
        char sdp[160]{};Wipe zero{sdp,sizeof sdp};
        std::snprintf(sdp,sizeof sdp,"a=ice-ufrag:%s\r\na=ice-pwd:%s\r\na=ice-options:ice2\r\n",
                      attrs[other],attrs[other+1]);
        if(juice_set_local_ice_attributes(agent,attrs[local],attrs[local+1])!=JUICE_ERR_SUCCESS)return false;
        if(hostSide && juice_set_remote_description(agent,sdp)!=JUICE_ERR_SUCCESS)return false;
        if(juice_gather_candidates(agent)!=JUICE_ERR_SUCCESS)return false;
        return hostSide || juice_set_remote_description(agent,sdp)==JUICE_ERR_SUCCESS;
    }
    Candidate advertisement(Time now){
        std::lock_guard<std::mutex> guard(gate);
        if(relay.port)return relay;
        // A server timeout must not prevent an independent direct check.
        return !allocated || gathered || now-started>=5000?reflex:Candidate{};
    }
    void accept(Candidate c){
        // At most one numeric public endpoint per authenticated generation.
        if(remote.port || !c.valid())return;
        char address[INET_ADDRSTRLEN]{},sdp[156]{};
        if(!InetNtopA(AF_INET,&c.ip,address,sizeof address))return;
        std::snprintf(sdp,sizeof sdp,"a=candidate:aux 1 UDP %u %s %u typ %s raddr 0.0.0.0 rport 0",
            c.relay?16777215u:1694498815u,address,c.port,c.relay?"relay":"srflx");
        if(juice_add_remote_candidate(agent,sdp)==JUICE_ERR_SUCCESS)remote=c;
    }
    bool usesTurn(bool *known=nullptr)const{
        if(known)*known=false;
        if(!connected())return false;
        char local[JUICE_MAX_CANDIDATE_SDP_STRING_LEN]{},peer[JUICE_MAX_CANDIDATE_SDP_STRING_LEN]{};
        if(juice_get_selected_candidates(agent,local,sizeof local,peer,sizeof peer)!=JUICE_ERR_SUCCESS)return false;
        if(!*local || !*peer)return false;
        if(known)*known=true;
        if(std::strstr(local," typ relay") || std::strstr(peer," typ relay"))return true;
        // The peer-reflexive pair may refer to the very same advertised relay.
        if(!remote.relay)return false;
        char addr[48]{};uint32_t ip=0;unsigned port=0;
        return sscanf_s(peer,"a=candidate:%*s 1 UDP %*u %47s %u",addr,48u,&port)==2 &&
            InetPtonA(AF_INET,addr,&ip)==1 && ip==remote.ip && port==remote.port;
    }
    static void CALLBACK cleanup(PTP_CALLBACK_INSTANCE instance,void *arg){
        auto leg=static_cast<Leg*>(arg);
        FreeLibraryWhenCallbackReturns(instance,leg->module);
        delete leg;
    }
    static void stop(std::unique_ptr<Leg> &leg){
        if(!leg)return;
        {
            std::lock_guard<std::mutex> guard(leg->gate);
            leg->owner=nullptr;
        }
        // juice_destroy may join an outstanding DNS resolver. Keep that wait
        // off the game thread, including on an ICE restart and on room exit.
        if(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                              reinterpret_cast<LPCWSTR>(&cleanup),&leg->module)){
            const auto module=leg->module;
            auto *raw=leg.release();
            if(TrySubmitThreadpoolCallback(cleanup,raw,nullptr))return;
            FreeLibrary(module);
            leg.reset(raw);
        }
        leg.reset();
    }
};
} // namespace Turn
