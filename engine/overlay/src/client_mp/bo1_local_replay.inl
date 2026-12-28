// Record the primary local client's accepted game stream. A server-side
// Theater bot would occupy slot zero and change the match roster. This path
// uses T5's client demo reader/writer instead, with no extra network peer.
namespace NexoReplay {
static unsigned packets;
static int owned;
static bool roomOnDisk(){
    ULARGE_INTEGER available{};
    return fs_homepath && fs_homepath->current.string &&
        GetDiskFreeSpaceExA(fs_homepath->current.string,&available,nullptr,nullptr) &&
        available.QuadPart > (1024ull<<20);
}
static bool safeName(const char *s){
    if(!s || !*s || strlen(s)>63 || !strcmp(s,".") || strstr(s,".."))return false;
    for(;*s;++s){
        const auto c=static_cast<unsigned char>(*s);
        if(c<32 || strchr("<>:\"/\\|?*;",c))return false;
    }
    return true;
}
static void start(int slot){
    if(slot || !clientConnections || !BO1_Local())return;
    auto *clc=CL_GetLocalClientConnection(0);
    if(!clc || clc->demoplaying || Demo_IsPlaying() || clc->demoUseMemoryBuffer)return;
    if(owned && clc->demofile==owned && clc->demorecording)CL_StopRecord_f();
    owned=0;
    const char *map=Dvar_GetString("mapname");
    if(!map || I_strnicmp(map,"mp_",3) || Com_IsMenuLevel(map) ||
       clc->demorecording || clc->demofile || !Dvar_GetInt("nexo_record_matches"))return;
    if(!roomOnDisk()){
        Com_Printf(14,"NEXO replay skipped: less than 1 GiB free or storage unavailable.\n");
        return;
    }
    SYSTEMTIME t{};GetLocalTime(&t);
    char label[20]{},name[64]{},file[80]{};
    for(int i=0;i<19 && map[i];++i){
        const char c=map[i];
        label[i]=(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'?c:'_';
    }
    Com_sprintf(name,sizeof name,"nexo_%04d%02d%02d_%02d%02d%02d_%03d_%u_%s",
        t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds,GetCurrentProcessId(),label);
    Com_sprintf(file,sizeof file,"%s.dm_7",name);
    if(FS_SV_FileExists(file,(char*)"demos"))return;
    owned=FS_SV_FOpenFileWrite(file,(char*)"demos");
    if(!owned){Com_PrintError(14,"NEXO local replay could not be opened.\n");return;}
    packets=0;
    clc->demofile=owned;
    clc->demoRecordStartTime=Sys_Milliseconds();
    clc->lastClientArchiveIndex=CL_GetLocalClientGlobals(0)->clientArchiveIndex;
    I_strncpyz(clc->demoName,name,sizeof clc->demoName);
    clc->demowaiting=0;
    clc->demorecording=1;
    Com_Printf(14,"NEXO recording POV %s\n",file);
}
static void commit(int slot,clientConnection_t *clc){
    if(slot || !owned || clc->demofile!=owned || !clc->demorecording)return;
    if((packets++&127u)!=0)return;
    FS_Flush(owned);
    if(!roomOnDisk() || FS_FTell(owned) >= (256u<<20) || !Dvar_GetInt("nexo_record_matches"))
        CL_StopRecord_f();
}
}
