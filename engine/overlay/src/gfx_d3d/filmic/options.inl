#include "policy.h"
#include <cwchar>
namespace NexoMotion {
static const dvar_s *mode,*quality,*strength,*angle,*reference,*normalized,*weapon,*radius,*cut,*nearLimit,*objects;
void init(){
    mode=_Dvar_RegisterInt("r_filmicMotionBlur",0,0,1,1u,"Cinematic motion blur");
    strength=_Dvar_RegisterFloat("r_filmicMotionBlurStrength",1,0,2,1u,"Exposure multiplier");
    quality=_Dvar_RegisterInt("r_filmicMotionBlurQuality",1,0,2,1u,"Gather quality: 8, 16, 24 taps");
    angle=_Dvar_RegisterFloat("r_filmicMotionBlurShutter",180,0,360,1u,"Shutter angle in degrees");
    reference=_Dvar_RegisterFloat("r_filmicMotionBlurReferenceFPS",60,24,240,1u,"Reference frame rate");
    normalized=_Dvar_RegisterInt("r_filmicMotionBlurNormalize",1,0,1,1u,"Normalize exposure to reference frame rate");
    radius=_Dvar_RegisterFloat("r_filmicMotionBlurRadius",24,2,48,1u,"Maximum radius at 1080p");
    weapon=_Dvar_RegisterFloat("r_filmicMotionBlurViewmodelScale",.35f,0,1,1u,"Near field velocity scale");
    nearLimit=_Dvar_RegisterFloat("r_filmicMotionBlurNear",12,0,64,1u,"Near field threshold in game units");
    cut=_Dvar_RegisterFloat("r_filmicMotionBlurCut",128,8,1024,1u,"Camera cut in game units");
    objects=_Dvar_RegisterInt("r_filmicMotionBlurPerObject",0,0,1,1u,"Track animated XModel vertices");
}
// Poll only from the main window thread. The example is never read as user preferences.
void reload(){
    static DWORD lastPoll=0;
    static bool checked=false;
    static FILETIME stamp{};
    const DWORD now=GetTickCount();
    if(!mode || (checked && now-lastPoll<1000))return;
    lastPoll=now;checked=true;
    wchar_t file[MAX_PATH]{};
    DWORD len=GetModuleFileNameW(nullptr,file,MAX_PATH);
    if(!len||len>=MAX_PATH)return;
    auto slash=std::wcsrchr(file,L'\\');
    if(!slash)return;
    *slash=0;
    if(wcscat_s(file,L"\\NexoBO1\\config\\bo1_motion.ini"))return;
    WIN32_FILE_ATTRIBUTE_DATA attr{};
    if(!GetFileAttributesExW(file,GetFileExInfoStandard,&attr)){stamp={};return;}
    if(!CompareFileTime(&stamp,&attr.ftLastWriteTime) || attr.nFileSizeHigh ||
       attr.nFileSizeLow>8192 || (attr.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))return;
    struct Setting {const wchar_t *key; const dvar_s *var;float low,high;bool integer;};
    const Setting spec[]={
        {L"enabled",mode,0,1,true},{L"quality",quality,0,2,true},{L"strength",strength,0,2,false},
        {L"shutter_angle",angle,0,360,false},{L"reference_fps",reference,24,240,false},
        {L"normalize",normalized,0,1,true},{L"max_radius_1080p",radius,2,48,false},
        {L"viewmodel_scale",weapon,0,1,false},{L"viewmodel_z_threshold",nearLimit,0,64,false},
        {L"camera_cut_threshold",cut,8,1024,false},{L"per_object",objects,0,1,true}};
    float values[sizeof(spec)/sizeof(*spec)]{};
    bool present[sizeof(spec)/sizeof(*spec)]{};
    unsigned i=0;
    for(const auto &v:spec){
        wchar_t text[64]{},*end=nullptr;
        unsigned count=GetPrivateProfileStringW(L"motion",v.key,L"",text,64,file);
        if(count){
            const float n=std::wcstof(text,&end);
            if(count>=63 || end==text || *end || !(n>=v.low&&n<=v.high) || (v.integer && n!=int(n))){
                BO1_Trace("Motion: ignored invalid INI");stamp=attr.ftLastWriteTime;return;
            }
            present[i]=true;values[i]=n;
        }
        ++i;
    }
    i=0;
    for(const auto &v:spec){
        if(present[i]){
            if(v.integer)Dvar_SetIntByName(v.var->name,int(values[i]));
            else Dvar_SetFloatByName(v.var->name,values[i]);
        }
        ++i;
    }
    stamp=attr.ftLastWriteTime;
    BO1_Trace(va("Motion INI mode=%d quality=%d objects=%d",mode->current.integer,quality->current.integer,objects->current.integer));
}
struct Submission {Options o;unsigned frame;unsigned scene[4];};
static Submission submitted[2];
static int bank(const GfxBackEndData *data){return data==&s_backEndData[1];}
bool enabled(){return mode && mode->current.integer && strength->current.value>0 && angle->current.value>0;}
void tag(const GfxBackEndData *data,int index,unsigned scene){
    if(unsigned(index)>=4)return;
    auto &s=submitted[bank(data)];
    if(!index || s.frame!=unsigned(data->frameCount)){
        s.frame=data->frameCount;
        if(!enabled())
            s.o.mode=0;
        else s.o={1,quality->current.integer,objects->current.integer,normalized->current.integer,
                strength->current.value,angle->current.value,reference->current.value,radius->current.value,
                weapon->current.value,cut->current.value,nearLimit->current.value};
    }
    s.scene[index]=scene;
}
}
