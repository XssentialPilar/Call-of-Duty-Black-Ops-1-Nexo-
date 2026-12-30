#pragma once
#include <windows.h>
#include <cstring>
#include <string>
#include <vector>
namespace LanguageFile {
static bool read(const std::string &path,std::vector<unsigned char> &out,DWORD maxSize){
    HANDLE h=CreateFileA(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                         FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    BY_HANDLE_FILE_INFORMATION info{};
    bool ok=GetFileInformationByHandle(h,&info) && !(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))
        && !info.nFileSizeHigh && info.nFileSizeLow && info.nFileSizeLow<=maxSize;
    if(ok){
        out.resize(info.nFileSizeLow);
        DWORD n=0;ok=ReadFile(h,out.data(),info.nFileSizeLow,&n,nullptr) && n==info.nFileSizeLow;
    }
    CloseHandle(h);return ok;
}
// The first line is also consumed by T5. One bounded comment block follows
// it, then the original WIN_* records, byte-for-byte. No paths or free-form
// values are interpreted as track names. A malformed block is never replaced.
struct Tracks {
    std::string game,voice,subtitle;
    size_t first=0,tail=0;
    bool marked=false;
    std::string newline;
};
constexpr DWORD maxText=8191;
constexpr const char *beginBlock="// [NEXO.Languages]";
constexpr const char *endBlock="// [/NEXO.Languages]";
template<class Known>
static bool parse(const std::string &old,Tracks &t,Known known){
    if(old.empty() || old.size()>maxText || old.find('\0')!=std::string::npos)return false;
    t=Tracks{};
    t.first=old.compare(0,3,"\xef\xbb\xbf")==0?3:0;
    size_t end=old.find_first_of("\r\n",t.first);
    if(end==std::string::npos)end=old.size();
    t.game=old.substr(t.first,end-t.first);
    if(!known(t.game.c_str()))return false;
    t.newline=end==old.size()?"":old.compare(end,2,"\r\n")==0?"\r\n":old.substr(end,1);
    t.tail=end+t.newline.size();
    if(old.compare(t.tail,strlen(beginBlock),beginBlock)!=0)
        return old.find(beginBlock)==std::string::npos && old.find(endBlock)==std::string::npos;
    size_t pos=t.tail;
    auto line=[&](const std::string &key,std::string *value=nullptr){
        const size_t eol=old.find(t.newline,pos);
        if(eol==std::string::npos || eol-pos>64 || old.compare(pos,key.size(),key))return false;
        if(value){
            if(eol<=pos+key.size())return false;
            *value=old.substr(pos+key.size(),eol-pos-key.size());
            if(*value!="auto" && !known(value->c_str()))return false;
        }else if(eol!=pos+key.size())return false;
        pos=eol+t.newline.size();
        return true;
    };
    std::string text;
    if(!line(beginBlock) || !line("// Voices=",&t.voice) || !line("// GameText=",&text)
        || !line("// Subtitles=",&t.subtitle) || !line(endBlock) || text=="auto" ||
        old.find(beginBlock,pos)!=std::string::npos || old.find(endBlock,pos)!=std::string::npos)return false;
    // The T5 first line wins if somebody changed it while the game was closed.
    t.marked=true;t.tail=pos;
    return true;
}
template<class Known>
static bool load(const std::string &file,Tracks &tracks,Known known){
    std::vector<unsigned char> bytes;
    return read(file,bytes,maxText) && parse(std::string(bytes.begin(),bytes.end()),tracks,known);
}
enum class WriteTrack { All, Game, Voice, Subtitle };
template<class Known>
static bool update(const std::string &file,const char *language,Known known,
                   const char *voice=nullptr,const char *subtitle=nullptr,
                   WriteTrack edit=WriteTrack::All){
    if((voice==nullptr)!=(subtitle==nullptr) || (!voice && edit!=WriteTrack::All))return false;
    std::vector<unsigned char> raw;
    if(!read(file,raw,maxText))return false;
    const std::string old(raw.begin(),raw.end());
    Tracks t;
    if(!parse(old,t,known))return false;
    // Merge only the user's edit into the same snapshot checked at commit.
    // Runtime fallback values can be temporary while a download is verified.
    if(t.marked && edit!=WriteTrack::All){
        if(edit!=WriteTrack::Game)language=t.game.c_str();
        if(edit!=WriteTrack::Voice)voice=t.voice.c_str();
        if(edit!=WriteTrack::Subtitle)subtitle=t.subtitle.c_str();
    }
    auto valid=[&](const char *v){return !strcmp(v,"auto") || known(v);};
    if(!language || !known(language) || (voice && (!valid(voice) || !valid(subtitle))))return false;
    const std::string nl=t.newline.empty() && voice?"\r\n":t.newline;
    std::string next=old.substr(0,t.first)+language+nl;
    if(voice || t.marked){
        next+=beginBlock+nl+"// Voices="+(voice?voice:t.voice)+nl+"// GameText="+language+nl+
            "// Subtitles="+(subtitle?subtitle:t.subtitle)+nl+endBlock+nl;
    }
    next+=old.substr(t.tail);
    if(next==old)return true;
    if(next.size()>maxText)return false;
    const auto temp=file+".nexo-"+std::to_string(GetCurrentProcessId())+".tmp";
    HANDLE h=CreateFileA(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    DWORD wrote=0;
    bool ok=WriteFile(h,next.data(),DWORD(next.size()),&wrote,nullptr) && wrote==next.size() && FlushFileBuffers(h);
    CloseHandle(h);
    std::vector<unsigned char> check;
    if(ok)ok=read(temp,check,maxText) && check.size()==next.size() && !memcmp(check.data(),next.data(),next.size());
    if(ok)ok=read(file,check,maxText) && check==raw;
    const std::string backup=file+".nexo-original";
    if(ok && GetFileAttributesA(backup.c_str())==INVALID_FILE_ATTRIBUTES)ok=CopyFileA(file.c_str(),backup.c_str(),TRUE)!=0;
    if(ok)ok=ReplaceFileA(file.c_str(),temp.c_str(),nullptr,0,nullptr,nullptr)!=0;
    if(!ok)DeleteFileA(temp.c_str());
    return ok;
}
}
