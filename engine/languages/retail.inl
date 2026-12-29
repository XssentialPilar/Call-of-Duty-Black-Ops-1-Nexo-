// The installer and both T5 clients use this one read-only classifier.
// "Installed" is a fact about an individual track, never a folder name.
// IDs here are T5 slots, not positions in the StringEd pack manifest.
namespace Retail {
static constexpr const char *folders[]={
    "english","french","frenchcan","german","austrian","italian","spanish","british",
    "russian","polish","korean","japanese","czech","fulljap"
};
static constexpr const char *prefixes[]={
    "en_","fr_","fc_","ge_","ge_","it_","sp_","br_","ru_","po_","ko_","ja_","cz_","fj_"
};
constexpr unsigned game=1,subtitles=2;
static bool cue(std::string_view key){
    return key.find("_VOX_")!=key.npos || key.starts_with("VIDSUBTITLES_") || key.starts_with("SUBTITLES_");
}
static bool equal(const std::string &utf8,const wchar_t *expected){
    wchar_t text[64]{};
    if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,utf8.c_str(),-1,text,64))return false;
    auto *p=text;
    while(*p==L' ' || *p==L'\t')++p;
    auto end=p+wcslen(p);
    while(end>p && (end[-1]==L' ' || end[-1]==L'\t'))*--end=0;
    return CompareStringOrdinal(p,-1,expected,-1,TRUE)==CSTR_EQUAL;
}
struct Zone {
    std::map<std::string,std::string,std::less<>> ui,captions;
    static int __cdecl receive(void *p,const char *k,const char *v)noexcept{
        try{
            auto &self=*static_cast<Zone*>(p);
            if(!v || !*v || !v[strspn(v," \t\r\n")])return 1;
            auto &dst=cue(k)?self.captions:self.ui;
            if(dst.size()>=50000 || strlen(v)>4095)return 0;
            dst.insert_or_assign(k,v);
            return 1;
        }catch(...){return 0;}
    }
    bool interfaceReady(bool mp)const{
        // Don't accept a high count of unrelated strings as a usable UI.
        // Check independent families from both post-gfx dictionaries.
        if(ui.size()<(mp?7000u:5000u))return false;
        for(auto key:{"MENU_OPTIONS","MENU_GRAPHICS","MENU_SOUND","MENU_CONTROLS",
                      "MENU_PLAYER_NAME","MENU_MULTIPLAYER","MENU_CANCEL","MENU_SAVE",
                      "MENU_QUIT","MENU_ON","MENU_OFF","MPUI_CUSTOM_CLASSES","MPUI_SCORE"})
            if(!ui.contains(key))return false;
        auto family=[&](std::string_view prefix,unsigned minimum){
            auto it=ui.lower_bound(prefix);
            for(;minimum && it!=ui.end() && it->first.starts_with(prefix);++it)--minimum;
            return !minimum;
        };
        return family("MENU_",1400) && family("MPUI_",1200) && family("WEAPON_",300) &&
               family("PLATFORM_",200) && family("EXE_",150) &&
               (mp?(family("MP_",500) && family("CH_",200)) :
                   (family("ZOMBIE_",200) && family("SCRIPT_",100)));
    }
    bool matches(unsigned i)const{
        auto y=ui.find("MENU_YES"),n=ui.find("MENU_NO");
        if(y==ui.end() || n==ui.end() || !ui.contains("MENU_SETTINGS") || !ui.contains("MENU_BACK"))return false;
        auto pair=[&](const wchar_t *yes,const wchar_t *no){
            return equal(y->second,yes) && equal(n->second,no);
        };
        const auto back=[&](const wchar_t *v){return equal(ui.at("MENU_BACK"),v);};
        // Without its accent, "Si" is not a unique locale fingerprint.
        // Consult a *different* retail label before accepting such a dump.
        switch(i){
        case 0:case 7:return pair(L"yes",L"no");
        case 1:case 2:return pair(L"oui",L"non");
        case 3:case 4:return pair(L"ja",L"nein");
        case 5:return pair(L"s\u00ec",L"no") || pair(L"si'",L"no") ||
                      (pair(L"si",L"no") && back(L"indietro"));
        case 6:return pair(L"s\u00ed",L"no") ||
                      (pair(L"si",L"no") && (back(L"atr\u00e1s") || back(L"atras") || back(L"volver")));
        case 8:return pair(L"\u0434\u0430",L"\u043d\u0435\u0442");
        case 9:return pair(L"tak",L"nie");
        case 10:return pair(L"\uc608",L"\uc544\ub2c8\uc624") || pair(L"\ub124",L"\uc544\ub2c8\uc694");
        case 11:case 13:return pair(L"\u306f\u3044",L"\u3044\u3044\u3048");
        case 12:return pair(L"ano",L"ne");
        default:return false;
        }
    }
};
// A renamed chapter can have all 3,766 correct keys but the wrong text.
// The sound-bank suffix is not proof of the displayed language. Reject
// missing language evidence per chapter. Never use this gate to *select*
// a language: official slot, FF structure, paired anchors and cue digest
// are all independently required. A few names/loanwords do not suffice.
using Word=std::string_view;
static std::span<const Word> vocabulary(unsigned language){
    static constexpr Word en[]={
        "about","all","and","are","back","can","from","get","give",
        "going","have","help","here","him","how","into","just","know",
        "let","must","need","not","now","one","our","out","ready",
        "take","that","the","their","them","there","they","this","too",
        "was","what","will","with","you","your"
    };
    static constexpr Word fr[]={
        "allez","aux","avant","avec","avez","bien","bon","ces","cette",
        "comme","dans","des","du","elle","est","faire","fait","faut",
        "ils","je","les","leur","lui","maintenant","mais","notre","nous",
        "oui","par","pas","peut","plus","pour","quel","quoi","rien",
        "sans","sont","suis","sur","tous","tout","une","vite","vont",
        "vos","vous"
    };
    static constexpr Word de[]={
        "aber","alle","auf","das","dass","dem","den","der","die",
        "dir","dort","ein","eine","einen","geh","gut","hab","haben",
        "hat","hier","ich","ihr","ist","jetzt","kein","komm","kommt",
        "mach","meine","mich","mir","mit","muss","nach","nein","nicht",
        "noch","nur","schon","sein","sich","sie","sind","und","uns",
        "vor","was","weg","wieder","wir","zum"
    };
    static constexpr Word it[]={
        "alla","allora","altro","anche","andare","avanti","che","chi","ci",
        "cosa","dal","dei","del","della","dobbiamo","dove","fai","fatto",
        "gli","grazie","hai","hanno","lui","mio","nel","noi","non",
        "nostro","ora","per","posso","potete","quale","quelli","quello","questa",
        "questo","qui","senza","siamo","sono","sta","stai","sul","suo",
        "tieni","tuo","tutti","tutto","via","vieni"
    };
    static constexpr Word es[]={
        "ahora","algo","bien","como","creo","cuando","del","desde","donde",
        "el","ellos","eres","esa","ese","eso","estamos","este","esto",
        "estos","estoy","fue","hacia","han","hay","hemos","las","los",
        "muy","nada","necesitamos","nos","nuestra","otra","para","pero","podemos",
        "por","puede","pueden","quiero","somos","son","soy","sus","tengo",
        "tiene","tienen","tienes","todo","todos","tres","tus","uno","vamos",
        "viene","voy"
    };
    static constexpr Word pl[]={
        "ale","byli","ci","ciebie","co","czas","czy","dalej","dam",
        "dla","dobrze","gdzie","ich","jak","jego","jest","jeszcze","kiedy",
        "kto","mam","mamy","masz","mnie","musimy","nas","nic","nie",
        "niech","oni","przez","sobie","tak","taki","tam","tamte","tego",
        "tej","ten","teraz","tobie","trzeba","tu","tutaj","twoje","tylko",
        "tym","widzi","wiem","wszystko"
    };
    static_assert(std::is_sorted(std::begin(en),std::end(en)) && std::is_sorted(std::begin(fr),std::end(fr))
        && std::is_sorted(std::begin(de),std::end(de)) && std::is_sorted(std::begin(it),std::end(it))
        && std::is_sorted(std::begin(es),std::end(es)) && std::is_sorted(std::begin(pl),std::end(pl)));
    switch(language){
    case 0:case 7:return en;
    case 1:case 2:return fr;
    case 3:case 4:return de;
    case 5:return it;
    case 6:return es;
    case 9:return pl;
    default:return {};
    }
}
static bool consistent(const Zone &z,Word stem,unsigned language){
    auto words=vocabulary(language);
    const bool russian=language==8,japanese=language==11 || language==13;
    if(words.empty() && !russian && !japanese)return true;
    unsigned matched=0,total=0,distinct=0;
    bool found[64]{};
    if(words.size()>std::size(found))return false;
    std::set<Word> samples;
    for(const auto &[key,raw]:z.captions){
        if(!key.starts_with(stem))continue;
        ++total;
        Word value(raw);
        const auto name=value.find(": ^7");
        if(name<120)value.remove_prefix(name+4);
        if(samples.size()<20)samples.insert(value);
        if(russian || japanese){
            // A voice pack can carry untranslated proper names, but prose
            // in these languages also uses Cyrillic or Japanese kana.
            wchar_t text[2048];
            const int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,value.data(),int(value.size()),text,2048);
            unsigned letters=0;
            for(int j=0;j<n;++j){
                wchar_t c=text[j];
                if(russian?(c>=0x410 && c<=0x44f):(c>=0x3041 && c<=0x30fa))++letters;
            }
            if(letters>=2)++matched;
            continue;
        }
        bool present=false;
        for(size_t at=0;at<value.size();){
            char token[16];
            size_t len=0;
            while(at<value.size()){
                const unsigned char ch=value[at++];
                const int lower=ch|32;
                if((lower<'a' || lower>'z') && ch<128)break;
                if(len<sizeof token)token[len]=char(lower);
                ++len;
            }
            if(len<2 || len>=sizeof token)continue;
            Word t(token,len);
            auto hit=std::lower_bound(words.begin(),words.end(),t);
            if(hit==words.end() || *hit!=t)continue;
            present=true;
            if(!found[hit-words.begin()]){
                found[hit-words.begin()]=true;
                ++distinct;
            }
        }
        if(present)++matched;
    }
    // The shortest chapter has 62 lines. Reject duplicated placeholders
    // and require evidence across the track, not just its first few rows.
    return samples.size()==20 && (words.empty()?matched*3>=total:distinct>=8 && matched*5>=total);
}
static constexpr struct Chapter {const char *name,*stem;unsigned count;} chapters[]={
    {"frontend","FRONTEND_VOX_",165},{"cuba","CUBA_VOX_",231},
    {"vorkuta","VORKUTA_VOX_",301},{"pentagon","PENTAGON_VOX_",62},
    {"fullahead","FULLAHEAD_VOX_",246},{"flashpoint","FLASHPOINT_VOX_",370},
    {"khe_sanh","KHE_SANH_VOX_",262},{"hue_city","HUE_CITY_VOX_",278},
    {"kowloon","KOWLOON_VOX_",151},{"river","RIVER_VOX_",294},
    {"creek_1","CREEK_1_VOX_",222},{"wmd_sr71","WMD_SR71_VOX_",116},
    {"wmd","WMD_VOX_",132},{"pow","POW_VOX_",282},{"rebirth","REBIRTH_VOX_",178},
    {"int_escape","INT_ESCAPE_VOX_",137},{"underwaterbase","UNDERWATERBASE_VOX_",184},
    {"outro","FRONTEND_VOX_",165}
};
static bool complete(const std::set<std::string> &names){
    if(names.size()<3766)return false;
    Hash hash;
    if(!hash.start())return false;
    std::string ids;
    ids.reserve(160000);
    for(const auto &name:names){ids+=name;ids+='\n';}
    return hash.consume(reinterpret_cast<Byte*>(ids.data()),ULONG(ids.size())) && hash.matches(cueDigest);
}
// Validation is separate from publishing. No data from an invalid fastfile
// is offered to a caller, even when a late alias or conversion fails.
static unsigned __cdecl inspect(const char *root,unsigned i,int multiplayer,NexoLocale::Sink emit,void *context)try{
    if(!root || !*root || i>=std::size(folders))return 0;
    if(i==4)i=3;
    const std::string dir=std::string(root)+"\\zone\\"+folders[i];
    const auto attr=GetFileAttributesA(dir.c_str());
    if(attr==INVALID_FILE_ATTRIBUTES || !(attr&FILE_ATTRIBUTE_DIRECTORY) ||
       (attr&FILE_ATTRIBUTE_REPARSE_POINT))return 0;
    const std::string prefix=dir+"\\"+prefixes[i];
    std::set<std::string> names;
    unsigned budget=64*1024*1024;
    bool good=true;
    auto load=[&](const char *id,Zone &z){
        const auto n=LocalizedZone::visit((prefix+id+".ff").c_str(),id,i,budget,Zone::receive,&z);
        if(!n || n>budget){z={};return false;}
        budget-=n;
        return true;
    };
    auto exists=[&](const char *id){
        // Some boot zones have no localization assets at all.
        if(!budget)return false;
        const unsigned limit=std::min(budget,8u*1024*1024);
        std::unique_ptr<Byte[]> buf(new Byte[limit]);
        const auto n=readZone((prefix+id+".ff").c_str(),id,buf.get(),limit);
        if(!n || n>budget)return false;
        budget-=n;
        return true;
    };
    auto send=[&](const auto &entries){
        if(emit)for(const auto &[k,v]:entries)if(!emit(context,k.c_str(),v.c_str())){good=false;break;}
    };
    auto import=[&](const Zone &z,const char *stem){
        unsigned count=0;
        for(const auto &[k,v]:z.captions)if(k.starts_with(stem)){names.emplace(k);++count;}
        if(!consistent(z,stem,i))return 0u;
        if(emit)for(const auto &[k,v]:z.captions){
            if(k.starts_with(stem) && !emit(context,k.c_str(),v.c_str())){good=false;break;}
        }
        return count;
    };
    Zone sp,mp;
    if(!load("code_post_gfx",sp) || !sp.matches(i))return 0;
    const bool mpPresent=load("code_post_gfx_mp",mp);
    const bool mpMatches=mpPresent && mp.matches(i);
    bool playable=sp.interfaceReady(false) && mpMatches && mp.interfaceReady(true);
    if(!playable && sp.captions.size()<155)return 0;
    if(multiplayer){if(mpMatches)send(mp.ui);}
    else send(sp.ui);
    bool sub=import(sp,"VIDSUBTITLES_")>=155;
    for(const auto &chapter:chapters){
        Zone z;
        if(!load(chapter.name,z)){
            if(!strcmp(chapter.name,"frontend"))playable=false;
            sub=false;continue;
        }
        if(import(z,chapter.stem)<chapter.count)sub=false;
        send(z.ui);
    }
    if(playable){
        for(auto id:{"code_pre_gfx","common","ui_mp"})if(!exists(id)){playable=false;break;}
        for(auto id:{"code_pre_gfx_mp","common_mp","common_zombie"}){
            Zone z;
            if(!load(id,z)){playable=false;break;}
            if((multiplayer!=0)==(strcmp(id,"common_zombie")!=0))send(z.ui);
        }
    }
    if(emit && playable){
        for(auto id:{"terminal","zombie_theater","zombie_pentagon","zombie_moon","zombie_temple",
                     "zombie_cosmodrome","zombie_coast","zombietron","zombie_cod5_sumpf",
                     "zombie_cod5_factory","zombie_cod5_asylum","zombie_cod5_prototype"}){
            Zone z;
            if(load(id,z))send(z.ui);
        }
        // Patch wins over a base or map-local entry of the same name.
        Zone patch;
        if(load(multiplayer?"patch_mp":"patch",patch))send(patch.ui);
    }
    if(!good)return 0;
    return (playable?game:0u) | (sub && complete(names)?subtitles:0u);
}catch(...){return 0;}
} // namespace Retail

// A stateless installer probe, limited to the eight retail PC languages.
// Bits i and i+16 distinguish the original interface and dialogue tracks.
// No game code is loaded. The only input is an explicit installation root.
extern "C" __declspec(dllexport) unsigned __cdecl NexoRetail_v1(const wchar_t *path)try{
    if(!path || !*path || wcslen(path)>=MAX_PATH)return 0;
    char root[MAX_PATH*4]{};
    wchar_t roundtrip[MAX_PATH]{};
    if(!WideCharToMultiByte(CP_ACP,0,path,-1,root,int(std::size(root)),nullptr,nullptr) ||
       !MultiByteToWideChar(CP_ACP,0,root,-1,roundtrip,MAX_PATH) || wcscmp(path,roundtrip))return 0;
    std::string zone=std::string(root)+"\\zone";
    const auto attr=GetFileAttributesA(zone.c_str());
    if(attr==INVALID_FILE_ATTRIBUTES || !(attr&FILE_ATTRIBUTE_DIRECTORY) ||
       (attr&FILE_ATTRIBUTE_REPARSE_POINT))return 0;
    unsigned mask=0;
    for(unsigned i:{0u,1u,3u,5u,6u,8u,9u,11u}){
        const unsigned r=Retail::inspect(root,i,0,nullptr,nullptr);
        if(r&Retail::game)mask|=1u<<i;
        if(r&Retail::subtitles)mask|=1u<<(16+i);
    }
    return mask;
}catch(...){return 0;}
