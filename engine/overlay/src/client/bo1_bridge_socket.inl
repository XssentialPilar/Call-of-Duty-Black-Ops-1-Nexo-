// One background connection per PC and room. The worker sees only an opaque
// channel name and sealed packets. It never owns ICE agents or UI objects.
namespace Bridge {
#include "bo1_http_policy.inl"
using Bytes=std::vector<Byte>;
constexpr size_t maxBatch=48*1024,maxText=70*1024;
// Do not pace against the coarse Windows uptime tick. A late wakeup
// must not create a burst of catch-up sends.
constexpr unsigned minInterval=23; // <= 435 messages in any 10 seconds
constexpr unsigned sendAge=240,receiveAge=500;
uint64_t clockMs(){
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
struct Pacer {
    // Local high-resolution timer where available. Never change the
    // system timer resolution or sleep on the game thread.
    HANDLE timer=CreateWaitableTimerExW(nullptr,nullptr,0x2,TIMER_ALL_ACCESS);
    ~Pacer(){if(timer)CloseHandle(timer);}
    void wait(HANDLE event,DWORD delay){
        if(timer && delay && delay<=minInterval){
            LARGE_INTEGER due{};
            due.QuadPart=-10000LL*delay;
            if(SetWaitableTimer(timer,&due,0,nullptr,nullptr,FALSE)){
                HANDLE handles[]={event,timer};
                WaitForMultipleObjects(2,handles,FALSE,delay+10);
                return;
            }
        }
        WaitForSingleObject(event,delay);
    }
};
constexpr size_t tagSize=16,overhead=tagSize+28;
struct Message {
    std::string uid;
    Bytes body;
    uint64_t time;
};
struct Handle {
    HINTERNET value=nullptr;
    explicit Handle(HINTERNET v):value(v){}
    Handle(const Handle &)=delete;
    ~Handle(){if(value)WinHttpCloseHandle(value);}
};

// All WinHTTP operations and cleanup run off the game thread. Wait for the
// final callback before reusing the buffers, including on cancellation.
struct Operation {
    HANDLE wake,closed=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    HINTERNET handle=nullptr;
    std::atomic<bool> error{false},complete{false},read{false},written{true};
    WINHTTP_WEB_SOCKET_STATUS received{};
    explicit Operation(HANDLE event):wake(event){}
    Operation(const Operation &)=delete;
    static void CALLBACK notify(HINTERNET,DWORD_PTR context,DWORD status,LPVOID data,DWORD size){
        if(!context)return;
        auto &op=*reinterpret_cast<Operation*>(context);
        switch(status){
        case WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING:SetEvent(op.closed);return;
        case WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE:
        case WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE:op.complete=true;break;
        case WINHTTP_CALLBACK_STATUS_READ_COMPLETE:
            if(!data || size!=sizeof op.received){op.error=true;break;}
            std::memcpy(&op.received,data,size);op.read=true;break;
        case WINHTTP_CALLBACK_STATUS_WRITE_COMPLETE:op.written=true;break;
        case WINHTTP_CALLBACK_STATUS_REQUEST_ERROR:op.error=true;break;
        default:return;
        }
        SetEvent(op.wake);
    }
    bool attach(HINTERNET h){
        if(!h)return false;
        DWORD_PTR context=reinterpret_cast<DWORD_PTR>(this);
        if(!closed || !WinHttpSetOption(h,WINHTTP_OPTION_CONTEXT_VALUE,&context,sizeof context) ||
           WinHttpSetStatusCallback(h,notify,WINHTTP_CALLBACK_FLAG_HANDLES|
             WINHTTP_CALLBACK_FLAG_ALL_COMPLETIONS,0)==WINHTTP_INVALID_STATUS_CALLBACK){
            WinHttpCloseHandle(h);return false;
        }
        handle=h;return true;
    }
    void release(){
        if(handle){
            if(WinHttpCloseHandle(handle))WaitForSingleObject(closed,INFINITE);
            handle=nullptr;
        }
    }
    ~Operation(){release();if(closed)CloseHandle(closed);}
};
struct Pipe {
    HANDLE wake=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    HMODULE module=nullptr;
    std::wstring path;
    bool denied=false; // worker only, respect service policy and rate-limit responses
    std::atomic<bool> stop{false},online{false},failed{false};
    std::atomic<unsigned> generation{0};
    std::mutex lock;
    std::deque<Message> hello,in,out;
    size_t incoming=0,outgoing=0;
    ~Pipe(){if(wake)CloseHandle(wake);}
    void cancel(){stop=true;SetEvent(wake);}
    void trimOut(uint64_t now){
        while(!out.empty() && now-out.front().time>=sendAge){
            outgoing-=out.front().body.size();
            out.pop_front();
        }
    }
    bool queue(const std::string &target,Bytes &&box){
        if(stop || !online || box.size()<=overhead || box.size()+2>maxBatch)return false;
        {
            std::lock_guard<std::mutex> guard(lock);
            const auto now=clockMs();
            trimOut(now);
            if(stop || !online || out.size()>=512 || outgoing+box.size()>4*maxBatch)return false;
            outgoing+=box.size();
            out.push_back({target,std::move(box),now});
        }
        SetEvent(wake);
        return true;
    }
    bool take(bool greeting,Message &result){
        std::lock_guard<std::mutex> guard(lock);
        auto &source=greeting?hello:in;
        while(!source.empty()){
            incoming-=source.front().body.size();
            result=std::move(source.front());source.pop_front();
            if(clockMs()-result.time<receiveAge)return true;
        }
        return false;
    }
    // The itty.ws text protocol wraps one JSON string and assigns the sender
    // id. Join/leave notices are never evidence of a valid room or player.
    void consume(const std::string &text){
        constexpr char start[]="\"message\":\"NX1.";
        constexpr char author[]="\"uid\":\"";
        if(text.size()>maxText || text.size()<48 || text.front()!='{' || text.back()!='}')return;
        auto pos=text.find(start),who=text.find(author);
        if(pos==std::string::npos || who==std::string::npos)return;
        who+=sizeof author-1;pos+=sizeof start-1;
        auto end=text.find('"',who);
        if(end==std::string::npos || end<=who || end-who>48)return;
        auto sender=text.substr(who,end-who);
        for(char c:sender)if(!letterOrDigit(c) && c!='-' && c!='_')return;
        end=text.find('"',pos);
        if(end==std::string::npos || end==pos || (end-pos)%4 || end-pos>4*(maxBatch/3))return;
        for(auto i=pos;i<end;++i)
            if(!letterOrDigit(text[i]) && text[i]!='/' && text[i]!='+' && text[i]!='=')return;
        DWORD length=DWORD((end-pos)/4*3);
        Bytes data(length);
        if(!CryptStringToBinaryA(text.data()+pos,DWORD(end-pos),CRYPT_STRING_BASE64|CRYPT_STRING_STRICT,
                                 data.data(),&length,nullptr,nullptr))return;
        size_t at=0;
        std::lock_guard<std::mutex> guard(lock);
        const auto now=clockMs();
        for(auto *q:{&hello,&in}){
            while(!q->empty() && now-q->front().time>=receiveAge){
                incoming-=q->front().body.size();
                q->pop_front();
            }
        }
        while(at+2<=length){
            size_t n=size_t(data[at])*256+data[at+1];at+=2;
            if(n<=overhead || n>maxWire+overhead+64 || at+n>length || incoming+n>12*maxBatch)return;
            static constexpr Byte blank[tagSize]{};
            const bool greeting=!std::memcmp(data.data()+at,blank,tagSize);
            auto &dest=greeting?hello:in;
            if(dest.size()<(greeting?48u:1024u) && (!greeting || n<=128)){
                dest.push_back({sender,Bytes(data.data()+at,data.data()+at+n),now});
                incoming+=n;
            }
            at+=n;
        }
    }
    // Coalesce all destinations in one bounded frame. Unicast when the
    // batch has one recipient. Each packet has its own direction and key.
    bool batch(std::string &text){
        Bytes data;
        std::string target;
        {
            std::lock_guard<std::mutex> guard(lock);
            trimOut(clockMs());
            data.reserve((std::min)(maxBatch,outgoing+2*out.size()));
            while(!out.empty()){
                auto &m=out.front();
                size_t n=m.body.size();
                if(data.size()+n+2>maxBatch)break;
                if(data.empty())target=m.uid;
                else if(target!=m.uid)target.clear();
                data.push_back(Byte(n>>8));data.push_back(Byte(n));
                data.insert(data.end(),m.body.begin(),m.body.end());
                outgoing-=n;out.pop_front();
            }
        }
        if(data.empty())return false;
        text.clear();
        if(!target.empty()){text+='\x1f';text+=target;text+='\x1f';}
        text+="\"NX1.";
        size_t pos=text.size();
        DWORD n=DWORD(((data.size()+2)/3)*4+1);
        text.resize(pos+n);
        if(!CryptBinaryToStringA(data.data(),DWORD(data.size()),CRYPT_STRING_BASE64|CRYPT_STRING_NOCRLF,
                                 text.data()+pos,&n))return false;
        text.resize(pos+n);text+='"';
        return true;
    }
    bool wait(Operation &op){
        const auto end=GetTickCount64()+7500;
        while(!stop && !op.error && !op.complete){
            auto now=GetTickCount64();
            if(now>=end)return false;
            WaitForSingleObject(wake,DWORD(end-now));
        }
        return !stop && !op.error && op.complete.exchange(false);
    }
#include "bo1_bridge_winhttp.inl"
};
}
