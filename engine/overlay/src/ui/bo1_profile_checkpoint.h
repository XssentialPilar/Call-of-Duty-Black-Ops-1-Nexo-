#pragma once
#include <Windows.h>
#include <process.h>
#include <cstring>
#include "bo1_profile_store.h"

namespace bo1pad::store {
// The game thread owns the live book. The worker gets a value copy and only
// runs the existing verified commit. It never reads the live counters. A
// session change or exit joins it before the module can be retired.
class Checkpoint {
    Book staged{};
    HANDLE worker=nullptr;
    static unsigned __stdcall write(void *arg) {
        auto &job=*static_cast<Checkpoint *>(arg);
        return job.staged.commit(job.staged.data)?1u:0u;
    }
public:
    Checkpoint()=default;
    Checkpoint(const Checkpoint &)=delete;
    Checkpoint &operator=(const Checkpoint &)=delete;
    enum class Result { Idle, Pending, Saved, Failed };
    bool busy() const{return worker!=nullptr;}
    bool submit(const Book &source){
        if(busy())return false;
        staged=source;
        worker=reinterpret_cast<HANDLE>(_beginthreadex(nullptr,0,write,this,0,nullptr));
        return busy();
    }
    Result collect(Book &live,bool &dirty,bool wait){
        if(!busy())return Result::Idle;
        if(WaitForSingleObject(worker,wait?INFINITE:0)!=WAIT_OBJECT_0)
            return Result::Pending;
        DWORD code=0;
        const bool ok=GetExitCodeThread(worker,&code) && code==1;
        CloseHandle(worker);
        worker=nullptr;
        // A failed reread may follow a successful atomic publication. In
        // that case staged has advanced its baseline. Keep it for retry,
        // but never report a verified save without a successful reread.
        if(!ok && staged.saved.gen==live.saved.gen){
            dirty=true;
            return Result::Failed;
        }
        // Adopt the last committed baseline, retaining all newer samples.
        // Only the live user counters can change while a commit is pending.
        const auto newer=live.data;
        live=staged;
        dirty=!ok || std::memcmp(newer.user,live.data.user,sizeof newer.user)!=0;
        if(dirty){
            std::memcpy(live.data.user,newer.user,sizeof newer.user);
            live.data.checksum=hash(live.data);
        }
        return ok?Result::Saved:Result::Failed;
    }
};
}
