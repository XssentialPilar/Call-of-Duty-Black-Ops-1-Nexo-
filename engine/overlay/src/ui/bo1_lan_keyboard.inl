// Shared by the native room and by callers in ui_splitscreen.cpp.
// Positions are byte offsets at UTF-8 boundaries. The on-screen selection,
// masked display, movement and deletion consume one Unicode scalar at a time.
static void confirm();
static void back();
static void error(const char *);
static bool inputOpen(){return page==Page::InputName || page==Page::InputKey;}
static bool nameInput(){return page==Page::Name || page==Page::InputName;}
static void (*inputResult)(const char *)=nullptr;
static menuDef_t *inputParent=nullptr;
namespace Osk {
enum class Layer { Letters, Symbols, Accents };
enum class List { None, Options, Language };
enum class Shift { Lower, Once, Locked };
#include "bo1_keyboard_layouts.inl"
enum : int { ShiftKey=40, Symbols=41, Accents=42, Space=43, LanguageKey=47, Erase=48,
             EndKey=50, HomeKey=51, LeftKey=52, RightKey=53, Paste=54, Options=55,
             Control=56, Done=58, Reveal=60, Field=61, ListFirst=70 };
constexpr float leftKey=-165.f,pitch=33.f,keyY=4.f,step=24.f;
struct Editor {
    size_t cursor=0,anchor=0;
    int cell=20,choice=0;
    int column=0,bookPage=0;
    wchar_t pending=0;
    Shift shift=Shift::Once;
    Layer layer=Layer::Letters;
    List list=List::None;
    bool visible=false,stickCursor=false,localProfile=false;
};
static Editor edit;
static Language language=Language::English;
static int previousGame=-2;
static constexpr float layoutPitch=20.5f;
static constexpr int rowsPerColumn=(languageCount+1)/2;
static const char *value(){return password()?typing.get():nameInput()?draft:manual;}
static size_t length(){return password()?typing.used:std::strlen(value());}
constexpr size_t profileLimit=16;
static_assert(profileLimit<sizeof draft);
static bool profileCharacter(int c){return NexoLan::letterOrDigit(c) || c=='-' || c=='_';}
static bool profileText(const char *s,bool complete){
    size_t n=0;
    bool hasWord=false;
    for(;s[n];++n){
        if(n>=profileLimit || !profileCharacter(s[n]))return false;
        hasWord|=NexoLan::letterOrDigit(s[n]);
    }
    return !complete || (n>=3 && hasWord);
}
static const char *profileRule(){
    return LocalLanguage::caption("Use 3-16 characters (A-Z, a-z, 0-9, - or _). No spaces or periods.","Usa de 3 a 16 caracteres (A-Z, a-z, 0-9, - o _). Sin espacios ni puntos.");
}
static size_t limit(){return edit.localProfile?profileLimit:password()?LanSecret::capacity:nameInput()?NexoLan::maxName:21;}
static void reset(){
    const int game=LocalLanguage::current(LocalLanguage::Game);
    if(game!=previousGame){
        language=defaultLayout(game);
        previousGame=game;
    }
    edit=Editor{};
    edit.anchor=edit.cursor=length();
    edit.cell=page==Page::Direct?0:password()?35:20;
    edit.column=edit.cell%10;
    hovered=-1;
}
static size_t previous(size_t at){
    if(!at)return 0;
    const char *s=value();
    --at;
    while(at && (static_cast<unsigned char>(s[at])&0xc0)==0x80)--at;
    return at;
}
static size_t following(size_t at){
    const auto end=length();
    if(at>=end)return end;
    const char *s=value();
    ++at;
    while(at<end && (static_cast<unsigned char>(s[at])&0xc0)==0x80)++at;
    return at;
}
static void place(size_t at,bool extend=false){
    edit.cursor=(std::min)(length(),at);
    if(!extend)edit.anchor=edit.cursor;
}
static void stepCursor(int direction,bool extend=false){
    const bool selected=!extend && edit.anchor!=edit.cursor;
    if(direction<0)place(selected?(std::min)(edit.anchor,edit.cursor):previous(edit.cursor),extend);
    else place(selected?(std::max)(edit.anchor,edit.cursor):following(edit.cursor),extend);
}
static bool nameCharacter(int c){
    if(edit.localProfile)return profileCharacter(c);
    return NexoLan::nameChar(c) && (page!=Page::InputName || c!='.');
}
static bool replace(const char *s,size_t n){
    const size_t first=(std::min)(edit.cursor,edit.anchor),last=(std::max)(edit.cursor,edit.anchor);
    const size_t used=length(),maximum=limit();
    if(last>used || used>maximum || n>maximum-(used-(last-first))){
        error(edit.localProfile?profileRule():password()?(LocalLanguage::caption("Maximum 1 MiB.","Maximo 1 MiB.")):
              nameInput()?(LocalLanguage::caption("Maximum 20 characters.","Maximo 20 caracteres.")):
              (LocalLanguage::caption("Address too long.","Direccion demasiado larga.")));
        return false;
    }
    if(!n && first==last)return false;
    if(password()){
        // All callers supply complete UTF-8 strings. Never split a scalar
        // at the capacity boundary or keep a deleted tail in the buffer.
        if(!typing.bytes){
            if(!typing.append(s,n)){error("Unable to allocate input.");return false;}
            place(n);
            return true;
        }
    }else if(n){
        const bool name=nameInput();
        for(size_t i=0;i<n;i++){
            const int c=static_cast<unsigned char>(s[i]);
            if(name?!nameCharacter(c):!((c>='0' && c<='9') || c=='.' || c==':')){
                error(edit.localProfile?profileRule():page==Page::InputName?"A-Z    0-9    -    _":name?"A-Z    0-9    .    -    _":"0-9    .    :");
                return false;
            }
            if(c==' ' && ((!first && !i) || (i?s[i-1]:value()[first-1])==' '))return false;
        }
        if(name && s[n-1]==' ' && value()[last]==' ')return false;
    }
    auto *data=password()?typing.bytes.get():nameInput()?draft:manual;
    const size_t next=used-(last-first)+n;
    std::memmove(data+first+n,data+last,used-last+1);
    if(n)std::memcpy(data+first,s,n);
    if(next<used)SecureZeroMemory(data+next+1,used-next);
    if(password())typing.used=next;
    place(first+n);
    return true;
}
static void remove(bool forward=false){
    if(edit.cursor==edit.anchor)edit.anchor=forward?following(edit.cursor):previous(edit.cursor);
    if(replace(nullptr,0))sound(Cue::Type);
}
static void all(){edit.anchor=0;edit.cursor=length();}
static bool appendWide(const wchar_t *s,size_t available){
    if(!s || !available)return false;
    const size_t maximum=limit()-(length()-((std::max)(edit.cursor,edit.anchor)-(std::min)(edit.cursor,edit.anchor)));
    size_t chars=0;
    while(chars<available && chars<=maximum && s[chars])++chars;
    if(edit.localProfile && chars>maximum){error(profileRule());return false;}
    if(!chars || chars>maximum || chars>=available)return false;
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s,int(chars),nullptr,0,nullptr,nullptr);
    if(n<=0 || size_t(n)>maximum)return false;
    std::unique_ptr<char[]> bytes(new(std::nothrow) char[n]);
    if(!bytes)return false;
    const bool ok=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s,int(chars),bytes.get(),n,nullptr,nullptr)==n
        && replace(bytes.get(),size_t(n));
    SecureZeroMemory(bytes.get(),size_t(n));
    return ok;
}
static void paste(){
    bool added=false;
    if(OpenClipboard(nullptr)){
        HANDLE handle=GetClipboardData(CF_UNICODETEXT);
        if(handle){
            auto *s=static_cast<const wchar_t *>(GlobalLock(handle));
            if(s){
                added=appendWide(s,GlobalSize(handle)/sizeof(wchar_t));
                GlobalUnlock(handle);
            }
        }
        CloseClipboard();
    }
    if(added){message[0]=0;sound(Cue::Type);}
    else if(!message[0])error(LocalLanguage::caption("Could not paste the complete text.","No se pudo pegar el texto completo."));
}
static bool writeChar(wchar_t c){
    if(c<32 || c==127)return false;
    char utf8[4]{};
    const int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,&c,1,utf8,4,nullptr,nullptr);
    const bool accepted=n>0 && replace(utf8,size_t(n));
    SecureZeroMemory(utf8,sizeof utf8);
    if(accepted)sound(Cue::Type);
    return accepted;
}
static void physical(int c){
    // Wide characters from the game window are distinct from T5 legacy
    // single-byte events. Only commit a complete UTF-16 scalar.
    const wchar_t previousHigh=edit.pending;
    edit.pending=0;
    if((c&0xffff0000u)==0x200000u){
        const wchar_t unit=wchar_t(c);
        if(unit>=0xd800 && unit<=0xdbff){edit.pending=unit;return;}
        if(unit>=0xdc00 && unit<=0xdfff){
            if(previousHigh){
                wchar_t pair[]={previousHigh,unit,0};
                if(appendWide(pair,3))sound(Cue::Type);
                SecureZeroMemory(pair,sizeof pair);
            }
            return;
        }
        if(unit>=128){writeChar(unit);return;}
        c=int(unit);
    }
    if(c==3){
        // Copy public text only. Even a temporarily revealed match password
        // must not be copied into the Windows clipboard history.
        if(password())return;
        const size_t a=(std::min)(edit.cursor,edit.anchor),b=(std::max)(edit.cursor,edit.anchor);
        const std::string selection=a==b?value():std::string(value()+a,b-a);
        if(selection.empty())return;
        if(NexoOnline::copyName(selection.c_str()))sound(Cue::Click);
        else error(LocalLanguage::caption("Could not copy.","No se pudo copiar."));
        return;
    }
    if(c==22){paste();return;}
    if(c==1){all();return;}
    if(c<32 || c>255 || c==127)return;
    if(page==Page::Direct && (c=='+' || c==';'))c=':';
    const char byte=char(c);
    wchar_t wc=0;
    if(MultiByteToWideChar(CP_ACP,MB_ERR_INVALID_CHARS,&byte,1,&wc,1))writeChar(wc);
    else error(LocalLanguage::caption("Invalid character.","Caracter no valido."));
}
static bool direct(){return page==Page::Direct;}
static const char *languageName(){return layouts[int(language)].code;}
static bool bookOpen(){return password() && edit.layer==Layer::Accents && book(language);}
static bool pageKey(int i){return (i==38 || i==39) && bookOpen();}
static wchar_t character(int i){
    if(i<0 || i>=40)return 0;
    if(direct())return i<10?L"1234567890"[i]:i==10?L'.':i==15?L':':0;
    const bool upper=edit.shift!=Shift::Lower;
    if(edit.layer==Layer::Symbols){
        if(nameInput()){
            if(i<10)return L"1234567890"[i];
            if(page==Page::InputName)return i==10?L'-':i==15?L'_':0;
            return i==10?L'-':i==13?L'_':i==16?L'.':0;
        }
        constexpr wchar_t symbols[]=L"1234567890" L"!@#$%&*()?" L"+`=|\\:;\"'~" L"[]{}<>^/.,";
        static_assert(sizeof(symbols)/sizeof(*symbols)==41);
        return symbols[i];
    }
    if(password() && i>=10){
        const int slot=i-10;
        if(bookOpen()){
            if(i>=38)return i==38?L'<':L'>';
            const auto *chars=book(language)+edit.bookPage*28;
            for(int j=0;j<slot;++j)if(!chars[j])return 0;
            return chars[slot];
        }
        if(auto c=alternate(language,slot,upper,edit.layer==Layer::Accents))return c;
    }
    if(edit.layer==Layer::Accents){
        constexpr wchar_t high[]=L"1234567890" L"\u00c1\u00c9\u00cd\u00d3\u00da\u00d1\u00dc\u00c7\u00bf\u00a1"
            L"\u00c0\u00c8\u00cc\u00d2\u00d9\u00c4\u00cb\u00cf\u00d6\u00df" L"\u00c2\u00ca\u00ce\u00d4\u00db\u00c3\u00d5\u00c6\u00d8\u00c5";
        constexpr wchar_t low[]=L"1234567890" L"\u00e1\u00e9\u00ed\u00f3\u00fa\u00f1\u00fc\u00e7\u00bf\u00a1"
            L"\u00e0\u00e8\u00ec\u00f2\u00f9\u00e4\u00eb\u00ef\u00f6\u00df" L"\u00e2\u00ea\u00ee\u00f4\u00fb\u00e3\u00f5\u00e6\u00f8\u00e5";
        static_assert(sizeof(high)==sizeof(low) && sizeof(high)/sizeof(*high)==41);
        return upper?high[i]:low[i];
    }
    if(i<10)return L"1234567890"[i];
    const wchar_t *layout=language==Language::French?L"AZERTYUIOPQSDFGHJKLMWXCVBN.":
        language==Language::German?L"QWERTZUIOPASDFGHJKL YXCVBNM":L"QWERTYUIOPASDFGHJKL ZXCVBNM";
    if(i>=37)return i==37?L'-':i==38?L'_':password()?L'/':L'.';
    wchar_t c=layout[i-10];
    if(i==29 && language!=Language::French && nameInput())return page==Page::InputName?L'-':L'.';
    if(i==29 && language!=Language::French)c=language==Language::Spanish?(upper?L'\u00d1':L'\u00f1'):L'"';
    if(!upper && c>=L'A' && c<=L'Z')c+=L'a'-L'A';
    return c;
}
static int span(int i){
    if(direct() && (i==10 || i==15))return 5;
    if(nameInput() && edit.layer==Layer::Symbols && i>=10 && i<20)
        return page==Page::InputName?5:i==16?4:3;
    if(i==Space)return 4;
    return i==Erase || i==Control || i==Done?2:1;
}
static bool available(int i){
    if(i<0 || i>=60)return false;
    if(i<40)return character(i)!=0 && (!nameInput() || nameCharacter(character(i)));
    if(i==Space && edit.localProfile)return false;
    if(i==ShiftKey || i==Space || i==LanguageKey || i==Symbols)return !direct();
    if(i==Accents)return password();
    return i==Erase || i==EndKey || i==HomeKey || i==LeftKey || i==RightKey ||
        i==Paste || i==Options || i==Control || i==Done;
}
static int at(int row,int col){
    for(int i=row*10;i<row*10+10;++i)
        if(available(i) && i%10<=col && i%10+span(i)>col)return i;
    return -1;
}
static int count(){return edit.list==List::Language?languageCount:direct()?4:password()?5:6;}
static const char *option(int i){
    if(edit.list==List::Language){
        return LocalLanguage::label(layouts[i].locale);
    }
    if(!i)return LocalLanguage::caption("Select all","Seleccionar todo");
    if(i==1)return LocalLanguage::caption("Paste","Pegar");
    if(i==2)return LocalLanguage::caption("Clear","Borrar todo");
    if(i==3 && !direct())return LocalLanguage::caption("Keyboard language","Idioma del teclado");
    if(i==4 && !password())return LocalLanguage::caption("Copy","Copiar");
    return LocalLanguage::caption("Back","Volver");
}
static void menu(List which){
    edit.list=which;
    edit.choice=which==List::Language?int(language):0;
    hovered=-1;
}
static void select(int i){
    edit.cell=i;edit.column=i%10;
}
static void setLayer(Layer layer){
    // Keep the text selection and case mode. A shortcut can change layers
    // while focus is on a key that doesn't exist on the new layout.
    edit.layer=layer;
    edit.bookPage=0;
    if(!available(edit.cell)){
        const int sameColumn=at(edit.cell/10,edit.column);
        select(sameColumn>=0?sameColumn:layer==Layer::Symbols?Symbols:20);
    }
    hovered=-1;
}
static void moveKey(int dx,int dy){
    if(edit.list!=List::None){
        const int advance=(edit.list==List::Language?dx*rowsPerColumn:dx)+dy;
        navigate(edit.choice,(edit.choice+count()+advance)%count());
        return;
    }
    // The IPv4 layout only has Erase in this row. Allow the pad to leave it.
    if(dx && direct() && edit.cell==Erase){dy=dx;dx=0;}
    int r=edit.cell/10,c=edit.column;
    // On a sparse row vertical navigation may have used a nearby key.
    // Move horizontally from that actual key rather than the old column.
    if(dx && at(r,c)!=edit.cell)c=edit.cell%10;
    for(int j=0;j<10;j++){
        r=(r+6+dy)%6;
        if(dx)c=(c+10+dx)%10;
        for(int distance=0;distance<(dx?1:10);++distance){
            for(int sign:{1,-1}){
                int col=c+sign*distance;
                if(col<0 || col>=10)continue;
                int i=at(r,col);
                if(i>=0 && i!=edit.cell){
                    if(dx)edit.column=col;
                    navigate(edit.cell,i);return;
                }
            }
        }
    }
}
static void activate(int i){
    if(edit.list!=List::None){
        const int optionIndex=edit.choice;
        const bool changing=edit.list==List::Language;
        menu(List::None);
        if(changing){language=Language(optionIndex);setLayer(Layer::Letters);}
        else if(!optionIndex)all();
        else if(optionIndex==1){paste();return;}
        else if(optionIndex==2){all();remove();return;}
        else if(optionIndex==3 && !direct())menu(List::Language);
        else if(optionIndex==4 && !password()){physical(3);return;}
        sound(Cue::Click);return;
    }
    if(i==Reveal && password()){edit.visible=!edit.visible;sound(Cue::Click);return;}
    if(!available(i))return;
    if(pageKey(i)){
        const int n=pageCount(language);
        edit.bookPage=(edit.bookPage+(i==38?n-1:1))%n;
        sound(Cue::Click);return;
    }
    if(i<40){
        const wchar_t c=character(i);
        if(writeChar(c) && edit.shift==Shift::Once && !bookOpen() &&
           ((c>=L'A' && c<=L'Z') || (c>=192 && c!=0xdf && c<0x3000)))
            edit.shift=Shift::Lower;
        return;
    }
    if(i==Space){writeChar(L' ');return;}
    if(i==Erase){remove();return;}
    if(i==Paste){paste();return;}
    sound(Cue::Click);
    switch(i){
        case ShiftKey:
            if(edit.layer==Layer::Symbols)setLayer(Layer::Letters);
            else edit.shift=edit.shift==Shift::Lower?Shift::Once:edit.shift==Shift::Once?Shift::Locked:Shift::Lower;
            break;
        case Symbols:setLayer(edit.layer==Layer::Symbols?Layer::Letters:Layer::Symbols);break;
        case Accents:setLayer(edit.layer==Layer::Accents?Layer::Letters:Layer::Accents);break;
        case LanguageKey:menu(List::Language);break;
        case EndKey:place(length());break;
        case HomeKey:place(0);break;
        case LeftKey:stepCursor(-1);break;
        case RightKey:stepCursor(1);break;
        case Options:menu(List::Options);break;
        case Control:edit.stickCursor=!edit.stickCursor;break;
        case Done:edit.visible=false;confirm();break;
    }
}
static int fieldHit(float px);
static int hit(float px,float py){
    if(edit.list!=List::None){
        if(edit.list==List::Language){
            if(px<leftKey || px>=-leftKey || py<keyY || py>=keyY+rowsPerColumn*layoutPitch)return -1;
            const int row=int((py-keyY)/layoutPitch);
            const int id=(px>=0?rowsPerColumn:0)+row;
            if(id>=count() || py-keyY-row*layoutPitch>=layoutPitch-1.f || (px>=-2 && px<0))return -1;
            return ListFirst+id;
        }
        if(px>=leftKey && px<-leftKey && py>=keyY && py<keyY+count()*step)return ListFirst+int((py-keyY)/step);
        return -1;
    }
    if(py>=-67 && py<-36 && px>=-176 && px<176)return password() && px>=92?Reveal:Field;
    if(py<keyY || py>=keyY+6*step || px<leftKey || px>=-leftKey)return -1;
    const int r=int((py-keyY)/step),c=int((px-leftKey)/pitch);
    return at(r,c);
}
static void point(int hit){
    if(hit>=ListFirst)edit.choice=hit-ListFirst;
    else if(available(hit))select(hit);
}
static void key(int k,int down,int hit,float px){
    if(down>1 && k!=K_BACKSPACE && k!=K_DEL && k!=K_BUTTON_X && k!=K_BUTTON_LSHLDR && k!=K_BUTTON_RSHLDR &&
        k!=K_APAD_LEFT && k!=K_APAD_RIGHT && k!=K_APAD_UP && k!=K_APAD_DOWN &&
        k!=K_DPAD_LEFT && k!=K_DPAD_RIGHT && k!=K_DPAD_UP && k!=K_DPAD_DOWN &&
        k!=K_UPARROW && k!=K_DOWNARROW && k!=K_LEFTARROW && k!=K_RIGHTARROW)return;
    const bool shift=Key_IsDown(0,K_SHIFT)!=0;
    const bool left=k==K_LEFTARROW || k==K_DPAD_LEFT || k==K_APAD_LEFT;
    const bool right=k==K_RIGHTARROW || k==K_DPAD_RIGHT || k==K_APAD_RIGHT;
    const bool up=k==K_UPARROW || k==K_APAD_UP || k==K_DPAD_UP || k==K_MWHEELUP;
    const bool dn=k==K_DOWNARROW || k==K_APAD_DOWN || k==K_DPAD_DOWN || k==K_MWHEELDOWN;
    if(edit.list!=List::None){
        if(k==K_BUTTON_START || k==K_TAB){menu(List::None);sound(Cue::Back);}
        else if(k==K_ENTER || k==K_KP_ENTER || k==K_BUTTON_A || hit>=ListFirst || hit==okBtn)activate(edit.cell);
        else if(up || dn || left || right)moveKey(left?-1:right?1:0,up?-1:dn?1:0);
        return;
    }
    if(hit==Field){place(size_t(fieldHit(px)),shift);return;}
    if(hit>=0){activate(hit);return;}
    if(k==K_BUTTON_A){activate(edit.cell);return;}
    if(k==K_ENTER || k==K_KP_ENTER || hit==okBtn || k==K_BUTTON_RTRIG){activate(Done);return;}
    if(k==K_BACKSPACE || k==K_BUTTON_X || k==K_DEL){remove(k==K_DEL);return;}
    if(k==K_BUTTON_Y){activate(Space);return;}
    if(k==K_F2 || k==K_BUTTON_BACK){activate(Reveal);return;}
    if(k==K_BUTTON_LTRIG || k==K_TAB){activate(ShiftKey);return;}
    if(k==K_BUTTON_LSTICK || k==K_F3){activate(k==K_BUTTON_LSTICK && nameInput()?Symbols:Accents);return;}
    if(k==K_BUTTON_RSTICK){activate(Control);return;}
    if(k==K_F4){activate(Symbols);return;}
    if(k==K_BUTTON_START || k==K_F1){activate(Options);return;}
    if(k==K_HOME || k==K_END){place(k==K_HOME?0:length(),shift);return;}
    if(k==K_BUTTON_LSHLDR || k==K_BUTTON_RSHLDR || k==K_LEFTARROW || k==K_RIGHTARROW ||
       (edit.stickCursor && (k==K_APAD_LEFT || k==K_APAD_RIGHT))){
        stepCursor(left || k==K_BUTTON_LSHLDR?-1:1,shift);return;
    }
    if(up || dn || left || right)moveKey(left?-1:right?1:0,up?-1:dn?1:0);
}
} // namespace Osk
static bool appendWide(const wchar_t *text,size_t available){return Osk::appendWide(text,available);}
// The result is valid for the callback only. Online callers may immediately
// open their next prompt. The old result is wiped even in that case.
static void finishInput(bool accepted){
    auto fn=inputResult;
    inputResult=nullptr;
    inputParent=nullptr;
    const bool secret=password();
    char name[sizeof draft]{};
    LanSecret result;
    if(accepted && secret){result.bytes.swap(typing.bytes);result.used=typing.used;typing.used=0;}
    else if(accepted)strcpy_s(name,draft);
    typing.clear();
    page=Page::Closed;
    Osk::edit={};
    hovered=-1;
    draft[0]=message[0]=0;
    if(fn)fn(!accepted?nullptr:secret?result.get():name);
    SecureZeroMemory(name,sizeof name);
}
static bool openInput(bool secret,void (*result)(const char *utf8),const char *initial=nullptr,bool localProfile=false){
    if(page!=Page::Closed || !result || (secret && localProfile))return false;
    auto *m=Menu_GetFocused(&UI_GetInfo(0)->uiDC);
    if(!m)return false;
    typing.clear();
    draft[0]=message[0]=0;
    if(initial && *initial){
        if(secret){
            const auto n=strnlen_s(initial,LanSecret::capacity+1);
            if(n>LanSecret::capacity || !MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,initial,int(n),nullptr,0) ||
               !typing.append(initial,n))return false;
        }else if(localProfile){
            // An older LAN alias may use punctuation or be longer. Offer a
            // blank draft instead of silently truncating a player's name.
            if(Osk::profileText(initial,false))strcpy_s(draft,initial);
        }else{
            if(!NexoLan::validName(initial))return false;
            strcpy_s(draft,initial);
        }
    }
    inputParent=m;
    inputResult=result;
    page=secret?Page::InputKey:Page::InputName;
    Osk::reset();
    Osk::edit.localProfile=localProfile;
    if(auto *cl=CL_GetLocalClientGlobals(0)){
        std::memset(cl->mouseDx,0,sizeof cl->mouseDx);
        std::memset(cl->mouseDy,0,sizeof cl->mouseDy);
    }
    UI_GetInfo(0)->uiDC.isCursorVisible=0;
    return true;
}
