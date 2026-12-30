from pathlib import Path
import argparse
import hashlib
import sys
import shutil
import subprocess
import tempfile
from retail_fixtures import identifiers, synthesize, zone_file, LANGUAGES

parser = argparse.ArgumentParser(description="Test the T5 language selector with isolated synthetic packages.")
parser.add_argument("src", type=Path, help="Expanded engine/src with the NEXO overlay")
parser.add_argument("--english-root", type=Path, help="Also inspect English T5 zones from this installation, read-only")
args = parser.parse_args()
src = args.src.resolve()
project = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(project / "tools"))
import compile_text
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    compile_text.generate(root)
    packaged = root / "NexoBO1"
    packaged.mkdir()
    shutil.copytree(root / "bin/Languages", packaged / "Languages")
    with (root / "reference.bin").open("wb") as out:
        extra = compile_text.load(compile_text.SOURCE / "extra.en-US.json")
        for key, value in extra.items():
            out.write(b"\0" + key.encode("ascii") + b"\0" + value.encode("utf8") + b"\0")
        for index, code in enumerate(compile_text.CODES, 1):
            d = compile_text.load(compile_text.SOURCE / (compile_text.LOCALES[code] + ".json"))
            for key, value in d.items():
                out.write(bytes([index]) + key.encode("ascii") + b"\0" + value.encode("utf8") + b"\0")
        captions = compile_text.subtitle_packs(compile_text.SOURCE)
        for index, (tag, _) in enumerate(compile_text.LOCALE_IDS):
            for key, value in captions.get(tag, {}).items():
                out.write(bytes([128 + index]) + key.encode("ascii") + b"\0" + value.encode("utf8") + b"\0")
    grouped = identifiers(compile_text, args.english_root)
    for lang in ("english", "spanish", "german", "french"):
        synthesize(root, grouped, lang, partial=lang=="french", wrong_id=lang=="german", truncated=lang=="german")
    (root / "zone/german/ge_zombie_moon.ff").write_bytes(
        zone_file("zombie_moon", {"MENU_MOON": "Mond"}, "cp1252"))
    # Verify the eight PC languages and their original code pages in an
    # independent installation. Do not let it influence the mixed tests.
    all_pc = root / "retail"
    for lang in LANGUAGES:
        synthesize(all_pc, grouped, lang)
    for lang in ("spanish", "italian"):
        synthesize(root / "plain", grouped, lang, plain=True)
    synthesize(root / "plain", grouped, "russian", missing_menu=True)
    harness = root / "probe.cpp"
    harness.write_text(r'''
#define BO1_LOCAL_MODULES
#define KISAK_EXPERIMENTAL_SPLITSCREEN
#define NOMINMAX
#include <cassert>
#include <filesystem>
#include <fstream>
#include <thread>
#include <string>
#include <win32/bo1_languages.h>
namespace fs=std::filesystem;
std::string home=fs::current_path().string();
bool BO1_Local(){return true;}
const char *BO1_Home(){return home.c_str();}
const char *Sys_DefaultInstallPath(){return home.c_str();}
const char *mountedLocale="english";
const char *Win_GetLanguage(){return mountedLocale;}
int mountedSlot=0;
int SEH_GetCurrentLanguage(){return mountedSlot;}
struct Flag{struct {bool enabled;} current;} flags{}, *loc_language=&flags,*loc_forceEnglish=&flags;
unsigned voiceBits=(1u<<0)|(1u<<6),forcedProbes=0;
bool LocalLanguage::hasVoice(int i,const char *path){
    return unsigned(i)<14 && (voiceBits&(1u<<i)) && (!path || !strcmp(path,"spanish/sound/vox/line.wav"));
}
const char *va(const char *s,...){return s;}
void BO1_Trace(const char *s){fprintf(stderr,"%s\n",s);}
#include <win32/bo1_languages.inl>
#include <win32/bo1_locale_dialog.h>
extern "C" unsigned __cdecl NexoRetail_v1(const wchar_t *);
extern "C" const NexoLocale::Provider *__cdecl NexoLanguages_v1(std::uint32_t abi);
int main(int argc,char **argv){
    using namespace LocalLanguage;
    assert(!enabled() && !selectable(Game,6) && !assetLanguage("spanish"));
    scan();
    char safe[128]="no redirection";
    assert(!dub("english/sound/vox/line.wav",safe,128));
    assert(!strcmp(safe,"no redirection") && !mapLanguage("zombie_moon"));
    assert(voicePath("english/sound/vox/line.wav")==-1);
    assert(speechStream("spanish/sound/vox/line.wav")==-1);
    assert(!lookup("MENU_SETTINGS",false) && !choose(Game,6));
    // Simulate a new process after the matching library was restored.
    for(auto &track:chosen)track.store(-1);
    assert(!NexoLanguages_v1(NexoLocale::version-1));
    const auto *api=NexoLanguages_v1(NexoLocale::version);
    assert(NexoLocale::accept(api));
    // Model a Windows installation with no matching language preference.
    // This fixture expects the mounted English fallback regardless of the
    // test machine's display language. windows_preference.cpp covers matching.
    auto fixture=*api;
    fixture.preferred=[](unsigned){return -1;};
    fixture.voiceMask=[](int force){if(force)++forcedProbes;return voiceBits;};
    NexoLocale::service=&fixture;
    if(argc==1){
        // A reader can temporarily hold an otherwise complete pack without
        // changing its name, size or mtime. Closing it emits no write event.
        const wchar_t *catalog=L"../NexoBO1/Languages/es-419/localizedstrings/menu.str";
        HANDLE busy=CreateFileW(catalog,GENERIC_READ,0,nullptr,OPEN_EXISTING,0,nullptr);
        assert(busy!=INVALID_HANDLE_VALUE);
        const auto during=api->refresh(1);
        CloseHandle(busy);
        assert(during==0x3ffd && !api->text(1,"MENU_SETTINGS"));
        const auto start=GetTickCount();
        while(api->refresh(0)!=0x3fff && GetTickCount()-start<3200)Sleep(30);
        if(api->available()!=0x3fff || !api->text(1,"MENU_SETTINGS")){
            const unsigned afterRelease=api->available();
            fprintf(stderr,"Busy catalog: during=%04x after release=%04x forced=%04x\n",
                    during, afterRelease, api->refresh(1));
            return 3;
        }
        printf("PASS locked UI catalog recovered without a write or forced refresh\n");
    }
    const unsigned initialMask=api->refresh(1);
    if(initialMask!=0x3fff){
        fprintf(stderr,"Initial pack check failed in %s (%s), UI=%04x extensions=%04x subtitles=%04x\n",
                argv[0],argc==2?"retail":"fixture",initialMask,api->extensions(),api->subtitleMask());
        return 1;
    }
    if(argc==2){
        home=argv[1];
        assert(canMount(0,home));
        unsigned checked=0;
        for(auto &entry:fs::directory_iterator(fs::path(home)/"zone"/"english")){
            auto stem=entry.path().stem().string();
            if(entry.path().extension()!=".ff" || stem.compare(0,3,"en_"))continue;
            assert(mapLanguage(stem.c_str()+3));
            ++checked;
        }
        assert(checked>=9);
        assert(!mapLanguage("unknown_map_does_not_exist"));
        base=home;boot=0;index(0,true);
        assert(installed(Game,0) && installed(Subtitle,0));
        unsigned count=0;
        for(const auto &row:*tables[0])if(cue(row.first.c_str()))++count;
        printf("PASS English subtitle refs incl aliases: %u distinct\n",count);
        assert(count==3931-165);
        printf("PASS English zone identities: %u\n",checked);
        return 0;
    }
    assert(argc==1);
    assert(api->available()==0x3fff);
    const unsigned official=(1<<0)|(1<<1)|(1<<3)|(1<<5)|(1<<6)|(1<<8)|(1<<9)|(1<<11);
    assert(NexoRetail_v1(L"../retail")==((official<<16)|official));
    assert(NexoRetail_v1(L"plain")==((352u<<16)|96u));
    for(auto id:{"code_post_gfx","code_post_gfx_mp"}){
        fs::copy_file(std::string("plain/zone/spanish/sp_")+id+".ff",
                      std::string("plain/zone/italian/it_")+id+".ff",fs::copy_options::overwrite_existing);
    }
    assert(NexoRetail_v1(L"plain")==((320u<<16)|64u));
    assert(!canMount(5,"plain") && !canMount(8,"plain"));
    assert(canMount(6,"plain"));
    printf("PASS independent UI families, missing MP anchor and ambiguous unaccented Si\n");
    assert(NexoRetail_v1(L".")==((67u<<16)|65u));
    assert(api->verified() && api->extensions()==0x3fff);
    {
        const fs::path packs="../NexoBO1/Languages", english=packs/"en-US", latin=packs/"es-419";
        // Simulate deselecting all translated packs, then one pack only.
        fs::rename(packs,"all-packs");
        fs::create_directory(packs);
        fs::rename("all-packs/en-US",english);
        assert(api->verified() && api->available()==1 && api->extensions()==1 && !api->subtitleMask());
        fs::rename(english/"extensions","no-base");
        assert(!api->verified());
        fs::rename("no-base",english/"extensions");
        std::ofstream(latin)<<"not a directory";
        assert(!api->verified());
        fs::rename(latin,"wrong-type");
        fs::rename("all-packs/es-419",latin);
        assert(api->verified() && api->available()==3 && api->subtitleMask()==2);
        fs::rename(latin/"subtitles","no-captions");
        assert(!api->verified());
        fs::rename("no-captions",latin/"subtitles");
        fs::rename(latin/"localizedstrings","no-ui");
        assert(!api->verified());
        fs::rename("no-ui",latin/"localizedstrings");
        fs::rename(latin,"all-packs/es-419");
        fs::rename(english,"all-packs/en-US");
        fs::rename(packs,"empty-packs");
        fs::rename("all-packs",packs);
        // The provider inspects the executable's root, not the process CWD.
        const auto it=packs/"it-IT";
        fs::copy("../retail/zone/italian","../zone/italian",fs::copy_options::recursive);
        fs::rename(it,"absent-it");
        assert(!api->verified());
        fs::rename("absent-it",it);
        fs::rename(it/"subtitles","it-captions");
        assert(api->verified());
        fs::create_directory(it/"subtitles");
        assert(!api->verified());
        fs::rename(it/"subtitles","incomplete-captions");
        fs::rename(it/"localizedstrings","it-ui");
        assert(api->verified() && api->text(4,"#SETTINGS"));
        fs::create_directory(it/"localizedstrings");
        assert(!api->verified());
        fs::rename(it/"localizedstrings","incomplete-ui");
        fs::rename("../zone/italian/it_pow.ff","no-native-subtitles");
        assert(api->verified()); // Native menus with only NEXO extensions.
        fs::rename("it-captions",it/"subtitles");
        assert(api->verified());
        fs::rename("it-ui",it/"localizedstrings");
        fs::rename("no-native-subtitles","../zone/italian/it_pow.ff");
        fs::rename("../zone/italian","test-italian");
        assert(api->verified() && api->available()==0x3fff);
        printf("PASS base, selected, missing, partial and native-only language packages\n");
    }
    // A renamed English folder must not impersonate a French text track.
    fs::rename("zone/french","genuine");
    fs::create_directory("zone/french");
    for(const auto &f:fs::directory_iterator("zone/english")){
        const std::string dest="zone/french/fr_"+f.path().filename().string().substr(3);
        fs::copy_file(f.path(),dest);
    }
    assert(NexoRetail_v1(L".")==((65u<<16)|65u));
    fs::rename("zone/french","impostor");
    fs::rename("genuine","zone/french");
    printf("PASS 8 PC locales, mixed tracks, renamed English tree, damaged FF and cue substitution\n");
    // Even a valid localized file with the expected campaign key digest
    // must not hide the original user's separate UI and speech options.
    fs::rename("zone/french/fr_pow.ff","fr-pow-ok.ff");
    fs::copy_file("zone/english/en_pow.ff","zone/french/fr_pow.ff");
    assert(NexoRetail_v1(L".")==((65u<<16)|65u));
    fs::rename("zone/french/fr_pow.ff","fr-pow-renamed.ff");
    fs::rename("fr-pow-ok.ff","zone/french/fr_pow.ff");
    fs::rename("zone/spanish/sp_pentagon.ff","sp-pentagon-ok.ff");
    fs::copy_file("zone/french/fr_pentagon.ff","zone/spanish/sp_pentagon.ff");
    assert(NexoRetail_v1(L".")==((3u<<16)|65u));
    fs::rename("zone/spanish/sp_pentagon.ff","sp-pentagon-renamed.ff");
    fs::rename("sp-pentagon-ok.ff","zone/spanish/sp_pentagon.ff");
    assert(NexoRetail_v1(L".")==((67u<<16)|65u));
    printf("PASS original UI survives mismatched dialogue with all correct campaign IDs\n");

    // No translated game files are necessary to localize NEXO menus.
    fs::path fr="../NexoBO1/Languages/fr-FR/localizedstrings";
    fs::rename(fr,"skipped");
    assert(api->refresh(1)==0x3ffb && api->extensions()==0x3fff);
    assert(!api->text(2,"MENU_SETTINGS") && api->text(2,"#SETTINGS"));
    fs::rename("skipped",fr);
    assert(api->refresh(1)==0x3fff);
    std::ifstream reference("../reference.bin",std::ios::binary);
    unsigned verified=0,lines=0,tracks=0;
    for(int i;(i=reference.get())!=EOF;){
        std::string key,value;
        assert(std::getline(reference,key,'\0') && std::getline(reference,value,'\0'));
        const bool spoken=(i&128)!=0;
        i&=127;
        assert(i<14);
        if(spoken) {
            assert(i && !api->text(i,key.c_str()));
            tracks|=1u<<i;
            ++lines;
        }
        const char *got=spoken?api->subtitle(i,key.c_str()):api->text(i,key.c_str());
        if(!got || value!=got){
            fprintf(stderr,"Mismatch %d %s\n",i,key.c_str());
            return 2;
        }
        if(!spoken)++verified;
    }
    assert(verified>140000 && api->subtitleMask()==tracks);
    assert(!api->subtitle(1,"MENU_SETTINGS") && !api->subtitle(14,"CUBA_VOX_1"));
    assert(!api->subtitle(0,"CUBA_VOX_1") && !api->subtitle(1,nullptr));
    printf("PASS distinct subtitle tables: %u cues, mask %x\n",lines,tracks);
    if(tracks&2){
        const char *ptr=api->subtitle(1,"CUBA_VOX_1");
        assert(ptr);
        std::string orig=ptr;
        fs::path subs="../NexoBO1/Languages/es-419/subtitles/cuba.str";
        const auto stamp=fs::last_write_time(subs);
        std::fstream sub(subs,std::ios::in|std::ios::out|std::ios::binary);
        const auto byte=sub.get();
        assert(byte>=0);
        sub.seekp(0);sub.put(char(byte^1));sub.close();
        fs::last_write_time(subs,stamp);
        assert(api->refresh(1)==0x3fff && api->extensions()==0x3fff);
        assert((api->subtitleMask()^tracks)==2 && !api->subtitle(1,"CUBA_VOX_1"));
        assert(api->text(1,"MENU_SETTINGS") && orig==ptr && !api->verified());
        sub.open(subs,std::ios::in|std::ios::out|std::ios::binary);
        sub.put(char(byte));sub.close();
        fs::last_write_time(subs,stamp);
        assert(api->refresh(1)==0x3fff && api->subtitleMask()==tracks);
        assert(orig==ptr && ptr==api->subtitle(1,"CUBA_VOX_1") && api->verified());
        printf("PASS isolated caption failure, restoration, stable pointers\n");
    }
    printf("PASS provider round-trip: %u translations\n",verified);
    assert(!api->text(14,"MENU_SETTINGS") && !api->text(0,"MENU_SETTINGS"));
    assert(!api->text(1,nullptr) && !api->text(1,"SUBTITLES_UNKNOWN"));
    const char *kept=api->text(1,"MENU_SETTINGS");
    assert(kept);
    std::string before=kept;
    fs::path asset="../NexoBO1/Languages/es-419/localizedstrings/menu.str";
    auto tmp=asset;tmp+=".incomplete";
    auto expect=[&](unsigned bits){
        for(int j=0;j!=80 && api->refresh(0)!=bits;++j)Sleep(10);
        assert(api->available()==bits);
    };
    fs::rename(asset,tmp);
    expect(0x3ffd);
    assert(!api->text(1,"MENU_SETTINGS") && before==kept);
    fs::copy_file(tmp,asset);
    expect(0x3fff);
    std::fstream corrupt(asset,std::ios::in|std::ios::out|std::ios::binary);
    corrupt.put('Z');corrupt.close();
    expect(0x3ffd);
    fs::copy_file(tmp,asset,fs::copy_options::overwrite_existing);
    expect(0x3fff);
    fs::remove(tmp);
    assert(kept==api->text(1,"MENU_SETTINGS") && before==kept);
    const char *file="localization.txt";
    std::ofstream(file,std::ios::binary)<<"english\r\nkeep\r\n";
    assert(!strcmp(assetLanguage("spanish-419"),"english"));
    assert(!strcmp(systemText("WIN_ERROR"),"Error fatal"));
    assert(!systemText("MENU_BACK"));
    wchar_t buffer[4096]{};
    assert(BO1_LocaleWide(systemText("WIN_IMPROPER_QUIT_BODY"),buffer,4096));
    assert(wcsstr(buffer,L"no se cerr\u00f3 correctamente"));
    assert(!BO1_LocaleWide("\xff",buffer,4096));
    for(unsigned lang=1;lang<14;++lang)
        assert(BO1_LocaleWide(api->text(lang,"WIN_LOW_MEMORY_BODY"),buffer,4096) && buffer[0]);
    assert(!strcmp(assetLanguage("german"),"english"));
    assert(!strcmp(assetLanguage("spanish"),"spanish"));
    fs::create_directory("main");
    scan();
    assert(display()==0 && !installed(Game,3) && selectable(Game,3));
    assert(!installed(Game,1) && installed(Subtitle,1) && !installed(Voice,1));
    assert(!choose(Voice,1) && choose(Subtitle,1));
    LanguageFile::Tracks initial;
    assert(LanguageFile::load(file,initial,known) && initial.marked && initial.voice=="auto");
    for(const auto *folder:{"main","main_shared"}){
        const auto revision=textRevision(), probes=forcedProbes;
        fs::create_directory(folder); // main_shared may appear after startup.
        std::ofstream(fs::path(folder)/"download.iwd.part")<<"pending";
        for(int j=0;j<160 && forcedProbes==probes;++j){refresh();Sleep(10);}
        assert(forcedProbes>probes && revision==textRevision());
    }
    printf("PASS voice archive events probe both roots without reloading text\n");
    assert(!strcmp(lookup("CUBA_VOX_1",true),"french"));
    // Both tracks coexist until a selective installer update. Prefer retail
    // on this PC only. Caption choice must not change menu or voice tracks.
    if(tracks&2){
        assert(selectable(Subtitle,latinAmerica) && !installed(Subtitle,latinAmerica));
        assert(choose(Subtitle,latinAmerica) && display()==0 && current(Voice)==0);
        assert(!strcmp(lookup("CUBA_VOX_1",true),api->subtitle(1,"CUBA_VOX_1")));
        assert(!strcmp(lookup("vidsubtitles_0",false),api->subtitle(1,"VIDEOCUE")));
        assert(choose(Subtitle,1) && !strcmp(lookup("CUBA_VOX_1",true),"french"));
    }
    assert(!strcmp(lookup("vidsubtitles_0",false),"Vid\xc3\xa9o #$% french"));
    assert(!installed(Subtitle,3)); // same count, wrong POW identifier
    fs::rename("zone/french/fr_cuba.ff","spare.ff");
    refresh();
    assert(!installed(Subtitle,1) && selectable(Subtitle,1)==bundledSubtitles(1));
    assert(current(Subtitle)==(bundledSubtitles(1)?1:0));
    fs::rename("spare.ff","zone/french/fr_cuba.ff");
    refresh();
    assert(installed(Subtitle,1) && current(Subtitle)==1);
    fs::rename("zone/french/fr_code_post_gfx.ff","spare.ff");
    refresh();
    assert(!installed(Subtitle,1));
    fs::rename("spare.ff","zone/french/fr_code_post_gfx.ff");
    refresh();
    assert(installed(Subtitle,1) && current(Subtitle)==1);
    assert(choose(Game,6) && display()==6 && current(Voice)==0 && current(Subtitle)==1);
    assert(!strcmp(lookup("menu_settings",false),"spanish"));
    assert(!lookup("NO_SUCH_TEXT",false));
    assert(!strcmp(lookup("MP_POINTS_TO_WIN",false),"%s spanish"));
    assert(!strcmp(lookup("MPUI_CONTRACT_PROGRESS_SHORT",false),"&&1 / &&2 (&&3 %)"));
    assert(!strcmp(lookup("SCRIPT_COLLECTIBLE_FOUND",false),"spanish %1 / %2"));
    for(auto id:{"MP_EMPTY","MP_PLUS_AMOUNT","MP_PERCENT","MENU_BOGUS"})assert(!lookup(id,false));
    printf("PASS retail percent labels, typed arguments and rejected invalid formats\n");
    assert(!mapLanguage("zombie_moon"));
    mountedLocale="austrian";
    assert(!mapLanguage("zombie_moon"));
    mountedSlot=4;
    ZoneStamp cached{};
    assert(mapLanguage("zombie_moon",&cached));
    assert(mapLanguage("zombie_moon",&cached));
    // An exclusive reader need not trigger a directory notification.
    const char *moon="zone/german/ge_zombie_moon.ff";
    HANDLE busy=CreateFileA(moon,GENERIC_READ,0,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    assert(busy!=INVALID_HANDLE_VALUE);
    assert(!mapLanguage("zombie_moon",&cached) && !cached.length);
    CloseHandle(busy);
    assert(mapLanguage("zombie_moon",&cached));
    fs::rename(moon,"spare.ff");
    assert(!mapLanguage("zombie_moon",&cached) && !cached.length);
    fs::rename("spare.ff",moon);
    assert(mapLanguage("zombie_moon",&cached));
    fs::copy_file("zone/german/ge_zombie_moon.ff","zone/german/ge_zombie_coast.ff");
    assert(!mapLanguage("zombie_coast"));
    mountedLocale="english";
    mountedSlot=0;
    assert(mapLanguage("mp_stadium",&cached) && mapLanguage("mp_kowloon"));
    fs::copy_file("zone/english/en_mp_kowloon.ff","zone/english/en_mp_stadium.ff",fs::copy_options::overwrite_existing);
    assert(!mapLanguage("mp_stadium",&cached) && !cached.length);
    std::ofstream("zone/english/en_mp_kowloon.ff",std::ios::app|std::ios::binary)<<"trailing data";
    assert(!mapLanguage("mp_kowloon"));
    const auto *retained=lookup("TEST_FRONTEND_ONLY",false);
    assert(retained && !strcmp(retained,"spanish"));
    const auto initialBytes=stringBytes;
    fs::copy_file("zone/spanish/sp_frontend.ff","saved-ui.ff");
    std::atomic<bool> done=false;
    std::thread render([&]{
        while(!done.load()){
            const char *s=lookup("MENU_SETTINGS",false);
            if(s)assert(*s);
            assert(!strcmp(retained,"spanish"));
        }
    });
    for(int i=0;i<12;++i){
        const char *src=i%2?"saved-ui.ff":"zone/spanish/sp_ui_mp.ff";
        const char *other="zone/spanish/sp_frontend.ff";
        fs::copy_file(src,other,fs::copy_options::overwrite_existing);
        scanTracks(true);
        // An explicit Spanish (Spain) selection falls back to the mounted
        // language while its files are absent, then resumes on restoration.
        assert(installed(Game,6)==bool(i%2) && current(Game)==(i%2?6:0));
        assert(!strcmp(retained,"spanish"));
        assert(stringBytes<=initialBytes+1024);
    }
    done=true;
    render.join();
    scanTracks(true);
    assert(installed(Game,6) && stringBytes==initialBytes && retired.empty());
    char path[100]{};
    assert(choose(Voice,6) && dub("english/sound/vox/line.wav",path,100));
    assert(!strcmp(path,"spanish/sound/vox/line.wav"));
    assert(!dub("english/sound/vox/absent.wav",path,100));
    assert(voicePath("spanish/sound/dds/br/example.wav")==6);
    assert(voicePath("spanish\\sound\\voiceovers\\zmb\\example.wav")==6);
    assert(voicePath("spanish/sound/mid/example.wav")==6);
    assert(voicePath("spanish/sound/mus/licensed/example.wav")==-1);
    assert(voicePath("spanish/sound/evt/example.wav")==-1);
    assert(voicePath("spanish/sound/vox2/example.wav")==-1);
    assert(voicePath("spanish/sound")==-1);
    assert(voicePath("spanish/sound/vox/")==-1);
    assert(!dub("english/sound/mus/loop.wav",path,100));
    scan();assert(current(Voice)==6 && current(Subtitle)==1);
    auto readFile=[&](const char *f){
        std::ifstream in(f,std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in),{});
    };
    auto expected=[](const char *text,const char *voice="spanish",const char *sub="french"){
        return std::string(text)+"\r\n// [NEXO.Languages]\r\n// Voices="+voice+"\r\n// GameText="+text+
          "\r\n// Subtitles="+sub+"\r\n// [/NEXO.Languages]\r\nkeep\r\n";
    };
    assert(readFile(file)==expected("spanish"));
    assert(readFile("localization.txt.nexo-original")=="english\r\nkeep\r\n");
    // Removing a bank revokes playback immediately. Saving another setting
    // must not overwrite the missing track with the temporary fallback.
    voiceBits=1;
    refresh();
    assert(!selectable(Voice,6) && current(Voice)==0 && !dub("english/sound/vox/line.wav",path,100));
    assert(choose(Subtitle,0) && readFile(file)==expected("spanish","spanish","english"));
    voiceBits=0;
    refresh();
    assert(current(Voice)==-1 && choose(Game,0));
    assert(readFile(file)==expected("english","spanish","english"));
    voiceBits=65;
    refresh();
    assert(current(Voice)==6 && dub("english/sound/vox/line.wav",path,100));
    assert(choose(Game,6) && choose(Subtitle,1) && readFile(file)==expected("spanish"));
    printf("PASS voice preferences survive revocation, validation, unrelated edits and recovery\n");
    HANDLE lock=CreateFileA(file,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    assert(lock!=INVALID_HANDLE_VALUE && !choose(Game,0));
    assert(display()==6 && readFile(file)==expected("spanish"));
    CloseHandle(lock);
    assert(choose(Game,0) && display()==0 && !lookup("MENU_SETTINGS",false));
    assert(choose(Game,6) && installed(Game,6) && !bundled(6));
    assert(fs::remove("zone/spanish/sp_ui_mp.ff"));
    refresh();
    assert(!installed(Game,6) && !choose(Game,6) && display()==0);
    assert(!bundled(6) && !selectable(Game,6) && selectable(Game,latinAmerica));
    assert(!lookup("MENU_SETTINGS",false));
    assert(choose(Voice,0) && readFile(file)==expected("spanish","english"));
    assert(choose(Voice,6));
    assert(readFile(file)==expected("spanish"));
    assert(!strcmp(assetLanguage("spanish"),"english"));
    int seen=0;
    for(int i=0;i<count;i++)if(bundled(i)){
        assert(selectable(Game,i) && choose(Game,i) && display()==i);
        assert(i==0 || lookup("MENU_SETTINGS",false)!=nullptr);
        if(i>=nativeCount)assert(!installed(Voice,i) && !installed(Subtitle,i) && !installed(Game,i));
        assert(readFile(file)==expected(identifier(i)));
        scan();
        assert(display()==i && current(Voice)==6 && current(Subtitle)==1);
        ++seen;
    }
    assert(seen==14 && current(Subtitle)==1);
    scan();
    assert(display()==latinAmerica && spanish() && readFile(file)==expected("spanish-419"));
    assert(choose(Voice,0) && readFile(file)==expected("spanish-419","english"));
    scan();
    assert(display()==latinAmerica && current(Voice)==0 && current(Subtitle)==1);
    assert(choose(Subtitle,0) && readFile(file)==expected("spanish-419","english","english"));
    auto oldRevision=textRevision();
    assert(choose(Game,0) && readFile(file)==expected("english","english","english"));
    assert(textRevision()!=oldRevision && !lookup("MENU_SETTINGS",false));
    assert(lookup("MENU_INTEL",false) && !strcmp(lookup("MENU_INTEL",false),"Intel"));
    assert(!lookup("MENU_INTEL",true));
    assert(choose(Game,latinAmerica));
    assert(!strcmp(menu("Combat Knife"),"Cuchillo de combate"));
    assert(!strcmp(menu("Guard Baton"),"Bast\303\263n del guardia"));
    assert(!strcmp(menu("Shovel"),"Pala"));
    assert(!strcmp(systemText("WIN_ERROR"),"Error fatal"));
    assert(choose(Game,0));
    assert(readFile("localization.txt.nexo-original")=="english\r\nkeep\r\n");
    auto bad=expected("english","bogus");
    std::ofstream(file,std::ios::binary)<<bad;
    assert(!choose(Game,latinAmerica) && readFile(file)==bad);
    std::ofstream(file,std::ios::binary)<<"\xef\xbb\xbf" "english\nnative\n";
    assert(choose(Game,latinAmerica));
    scan();
    assert(display()==latinAmerica && readFile(file).find("\r")==std::string::npos);
    assert(readFile(file).find("\xef\xbb\xbf" "spanish-419\n")==0);
    assert(readFile(file).find("\nnative\n")!=std::string::npos);
}
'''.replace("VIDEOCUE", grouped["code_post_gfx"][0]).replace("CUBA_VOX_1", grouped["cuba"][1]).replace("vidsubtitles_0", grouped["code_post_gfx"][0].lower()), encoding="ascii")
    files = [src / "zlib" / (name + ".c") for name in
             ("adler32", "crc32", "inflate", "inftrees", "inffast", "zutil", "uncompr")]
    subprocess.run(["clang", "-std=c99", "-Wno-deprecated-non-prototype", "-O1", "-c", *files], cwd=root, check=True)
    for mode in ("KISAK_SP", "KISAK_MP"):
        exe = root / f"{mode}.exe"
        subprocess.run(["clang++", "-std=c++20", "-O1", "-D"+mode, "-I", src, harness,
                        "-I", root / "languages", project / "engine/languages/provider.cpp",
                        *root.glob("*.o*"), "-lbcrypt", "-o", exe], cwd=root, check=True)
        work = root / (mode + '-files')
        shutil.copytree(root / 'zone', work / 'zone')
        shutil.copytree(root / 'plain', work / 'plain')
        subprocess.run([exe], cwd=work, check=True)
        if args.english_root:
            subprocess.run([exe, args.english_root.resolve()], cwd=work, check=True)
        print("PASS", mode, "live text, independent tracks, bad packs, locked file, removal and recovery")
