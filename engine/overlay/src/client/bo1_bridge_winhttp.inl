    // Only the standalone test fixture can use a plaintext loopback mock.
    // Production uses a fixed TLS endpoint, OS trust roots, no redirects,
    // no cookies, no proxy credentials and no URL supplied by another player.
    void connect(){
        const wchar_t *server=L"itty.ws";
        INTERNET_PORT port=INTERNET_DEFAULT_HTTPS_PORT;
        DWORD flags=WINHTTP_FLAG_SECURE;
#if defined(NEXO_FILTER_TEST) && defined(NEXO_TEST_KEY)
        if(auto local=std::getenv("NEXO_TEST_BRIDGE_PORT")){
            int n=std::atoi(local);
            if(n<1024 || n>65535)return;
            server=L"127.0.0.1";port=INTERNET_PORT(n);flags=0;
        }
#endif
        Handle http(WinHttpOpen(L"NEXO-BO1/1",WINHTTP_ACCESS_TYPE_NO_PROXY,
                     WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,WINHTTP_FLAG_ASYNC));
        if(!http.value || !secureSession(http.value))return;
        Handle hostConnection(WinHttpConnect(http.value,server,port,0));
        if(!hostConnection.value || stop)return;
        Operation request(wake);
        if(!request.attach(WinHttpOpenRequest(hostConnection.value,L"GET",path.c_str(),
              nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,flags)))return;
        auto h=request.handle;
#if defined(NEXO_FILTER_TEST) && defined(NEXO_TEST_KEY)
        // A plaintext loopback fixture has no certificate context.
        if(!flags){
            if(!option(h,WINHTTP_OPTION_DISABLE_FEATURE,anonymous))return;
        }else
#endif
        if(!requestPolicy(h))return;
        if(!WinHttpSetOption(h,WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET,nullptr,0) ||
           !WinHttpSendRequest(h,WINHTTP_NO_ADDITIONAL_HEADERS,0,WINHTTP_NO_REQUEST_DATA,0,0,
                                reinterpret_cast<DWORD_PTR>(&request)) || !wait(request) ||
           !WinHttpReceiveResponse(h,nullptr) || !wait(request))return;
        HttpInfo info;
        if(flags && !checkProtocol(h,info))return;
        DWORD status=0,size=sizeof status;
        if(!WinHttpQueryHeaders(h,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
                 WINHTTP_HEADER_NAME_BY_INDEX,&status,&size,WINHTTP_NO_HEADER_INDEX))return;
        if(status==401 || status==403 || status==429)denied=true;
        if(status!=101 || stop)return;

        // Keep send and receive storage alive through HANDLE_CLOSING.
        Frame message;
        std::string send;
        std::array<char,16384> block{};
        Operation socket(wake);
        if(!socket.closed || !socket.attach(WinHttpWebSocketCompleteUpgrade(h,reinterpret_cast<DWORD_PTR>(&socket))))return;
        request.release();
        auto ws=socket.handle;
        bool reading=false;
        Pacer pacer;
        uint64_t next=0,drain=0,sent=0;
        ++generation;failed=false;online=true;
        while(!socket.error){
            auto now=clockMs();
            if(stop && !drain)drain=now+150; // allow the final encrypted lobby exit
            if(drain && now>=drain)break;
            if(socket.read.exchange(false)){
                reading=false;
                auto record=socket.received;
                if(record.eBufferType==WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE){
                    USHORT code=0;
                    Byte reason[128]{};
                    DWORD used=0;
                    if(WinHttpWebSocketQueryCloseStatus(ws,&code,reason,sizeof reason,&used)==NO_ERROR &&
                       (code==1008 || code==1009 || code==1013 || code>=4000))denied=true;
                    break;
                }
                if(!message.append(record,block.data(),block.size(),
                                   [this](const std::string &text){consume(text);}))break;
            }
            if(!reading && !drain){
                reading=true;
                if(WinHttpWebSocketReceive(ws,block.data(),DWORD(block.size()),nullptr,nullptr)!=NO_ERROR)break;
            }
            if(socket.written && now>=next && batch(send)){
                socket.written=false;
                if(WinHttpWebSocketSend(ws,WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE,
                                        send.data(),DWORD(send.size()))!=NO_ERROR)break;
                sent=clockMs();next=sent+minInterval;
            }
            if(!socket.written && now>sent+2500)break;
            if(drain && socket.written){
                std::lock_guard<std::mutex> guard(lock);
                if(out.empty())break;
            }
            now=clockMs();
            DWORD delay=drain?15:1000;
            if(socket.written && next>now)delay=(std::min)(delay,DWORD(next-now));
            if(socket.written && next<=now){
                std::lock_guard<std::mutex> guard(lock);
                if(!out.empty())continue;
            }
            pacer.wait(wake,delay);
        }
        online=false;
        if(!socket.error && socket.written)
            WinHttpWebSocketShutdown(ws,WINHTTP_WEB_SOCKET_SUCCESS_CLOSE_STATUS,nullptr,0);
    }
    // Debounce repeated paste/cancel cycles across successive rooms. Wait
    // on the worker only, so a direct route can start immediately.
    bool connectionSlot(){
        static std::atomic<uint64_t> next{0};
        while(!stop){
            auto start=next.load();
            const auto now=GetTickCount64();
            if(now<start)WaitForSingleObject(wake,DWORD(start-now));
            else if(next.compare_exchange_weak(start,now+250))return !stop;
        }
        return false;
    }
    static void CALLBACK worker(PTP_CALLBACK_INSTANCE instance,void *context){
        std::unique_ptr<std::shared_ptr<Pipe>> job(static_cast<std::shared_ptr<Pipe>*>(context));
        auto &self=**job;
        FreeLibraryWhenCallbackReturns(instance,self.module);
        CallbackMayRunLong(instance);
        unsigned delay=1200;
        while(self.connectionSlot()){
            const auto start=GetTickCount64();
            try{self.connect();}catch(...){}
            self.online=false;
            if(self.stop)break;
            self.failed=true;
            self.resetQueues();
            if(self.denied)break;
            if(GetTickCount64()-start>12000)delay=1200;
            const auto resume=GetTickCount64()+delay+(GetTickCount()%311);
            delay=(std::min)(delay*2,16000u);
            while(!self.stop){
                auto now=GetTickCount64();
                if(now>=resume)break;
                WaitForSingleObject(self.wake,DWORD(resume-now));
            }
        }
    }
    static std::shared_ptr<Pipe> open(const Byte *id,const Token &to=zero){
#if defined(NEXO_TEST_KEY) && defined(NEXO_TEST_MEMORY_PIPE)
        // In-memory regression fixture. No worker, DNS, sockets or credentials.
        return std::make_shared<Pipe>(to);
#elif defined(NEXO_TEST_KEY)
        const char *test=std::getenv("NEXO_TEST_BRIDGE");
        if(!test)return {};
        if(std::strcmp(test,"live")!=0){
#ifdef NEXO_FILTER_TEST
            if(std::strcmp(test,"offline")!=0 || !std::getenv("NEXO_TEST_BRIDGE_PORT"))return {};
#else
            return {};
#endif
        }
#endif
        // The relay sees an opaque release- and mode-specific channel. Even
        // the same random room ID on a different build maps elsewhere.
        Secret channel{};
        Byte scope[17]{};
        putRoomInt(scope,NexoVersion::release);
        scope[4]=Byte(seats);
        std::memcpy(scope+5,id,12);
        if(!digest(scope,sizeof scope,channel))return {};
        auto pipe=std::make_shared<Pipe>(to);
        pipe->path=zombies?L"/c/nx4z":L"/c/nx4m";
        constexpr wchar_t alphabet[]=L"0123456789abcdef";
        for(unsigned i=0;i<16;++i){
            pipe->path+=alphabet[channel[i]>>4];pipe->path+=alphabet[channel[i]&15];
        }
        auto job=std::make_unique<std::shared_ptr<Pipe>>(pipe);
        if(!pipe->wake || !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
              reinterpret_cast<LPCWSTR>(&worker),&pipe->module))return {};
        if(!TrySubmitThreadpoolCallback(worker,job.get(),nullptr)){
            FreeLibrary(pipe->module);return {};
        }
        job.release();
        return pipe;
    }
