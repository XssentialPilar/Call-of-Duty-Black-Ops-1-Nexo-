// Run on Windows with C++20. Only a newly created temporary directory is used.
#include "../../engine/overlay/src/live/bo1_stat_delta.h"
#include "../../engine/overlay/src/win32/bo1_language_file.h"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <thread>
#include <atomic>
namespace fs=std::filesystem;
int main(){
    LocalStats::Journal<8> events;
    unsigned char a[8]={0x55,0x0f},b[8]={0xcc,0x30},c[8]={0xff,0xff};
    assert(!events.push(true,63,2,c));
    assert(!events.push(true,0,33,c));
    assert(!events.push(true,0,0,c));
    assert(!events.push(false,0,1,nullptr));
    assert(!events.apply(a,b));
    assert(events.push(true,6,6,c));
    assert(events.push(false,5,5,c));
    c[0]=0;
    assert(events.push(false,6,1,c));
    assert(events.apply(a,b));
    assert(a[0]==0xb5 && a[1]==0x0f && b[0]==0xcc && b[1]==0x3f);
    assert(!events.apply(a,b));
    std::atomic<bool> done=false;
    std::thread producer([&]{
        unsigned char raw[8]={0,0,0,15,27,39,51};
        for(unsigned i=0;i<10000;i++){
            assert(events.push(false,24,32,raw));
        }
        done=true;
    });
    while(!done.load())events.apply(a,b);
    producer.join();events.apply(a,b);
    assert(a[3]==0x0f && b[3]==0);
    const fs::path dir=fs::temp_directory_path()/("bo1-language-"+std::to_string(GetCurrentProcessId()));
    assert(fs::create_directory(dir));
    const auto f=(dir/"localization.txt").string();
    const auto bak=f+".nexo-original";
    auto known=[](const char *s){return !strcmp(s,"english") || !strcmp(s,"spanish");};
    auto write=[&](const std::string &s){std::ofstream out(f,std::ios::binary);out<<s;assert(out.good());};
    auto read=[](const std::string &path){
        std::ifstream in(path,std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in),{});
    };
    const std::string bom="\xef\xbb\xbf",rest="\r\n\r\nWIN_ERROR\r\n\"Keep me\"\r\n";
    write(bom+"english"+rest);
    assert(!LanguageFile::update(f,"unknown",known));
    assert(LanguageFile::update(f,"spanish",known));
    assert(read(f)==bom+"spanish"+rest);
    assert(read(bak)==bom+"english"+rest);
    HANDLE hold=CreateFileA(f.c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    assert(hold!=INVALID_HANDLE_VALUE);
    assert(!LanguageFile::update(f,"english",known));
    CloseHandle(hold);assert(read(f)==bom+"spanish"+rest);
    assert(LanguageFile::update(f,"english",known));
    assert(read(f)==read(bak));
    write("english");assert(LanguageFile::update(f,"spanish",known) && read(f)=="spanish");
    write(std::string(4096,'x'));assert(!LanguageFile::update(f,"english",known));
    write("corrupt\nother");assert(!LanguageFile::update(f,"english",known));
    assert(read(f)=="corrupt\nother");
    fs::remove(f);fs::remove(bak);assert(fs::remove(dir));
}
