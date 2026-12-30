enum class Language { English,Spanish,French,German,Italian,Portuguese,Dutch,Polish,Turkish,
                      Russian,Ukrainian,Japanese,Korean,Chinese };
struct Layout { int locale; const char *code,*mode; };
static constexpr Layout layouts[]={
    {0,"EN","QWERTY"},{19,"ES","QWERTY"},{1,"FR","AZERTY"},{3,"DE","QWERTZ"},
    {5,"IT","QWERTY"},{14,"PT","ABNT2"},{16,"NL","QWERTY"},{9,"PL","QWERTY"},
    {15,"TR","TR Q"},{8,"RU","RU"},{17,"UK","UK"},{11,"JA","JIS"},
    {10,"KO","KO"},{18,"ZH","Pinyin"}
};
static constexpr int languageCount=int(sizeof(layouts)/sizeof(*layouts));
static Language defaultLayout(int game){
    if(game==6)return Language::Spanish;
    if(game==13)return Language::Japanese;
    for(int i=0;i<languageCount;++i)if(layouts[i].locale==game)return Language(i);
    return Language::English;
}
#include "bo1_keyboard_pages.inc"
static const wchar_t *book(Language lang){
    switch(lang){
        case Language::Japanese:return kana;
        case Language::Korean:return hangul;
        case Language::Chinese:return han;
        default:return nullptr;
    }
}
static int pageCount(Language lang){
    switch(lang){
        case Language::Japanese:return int((sizeof(kana)/sizeof(*kana)-1+27)/28);
        case Language::Korean:return int((sizeof(hangul)/sizeof(*hangul)-1+27)/28);
        case Language::Chinese:return int((sizeof(han)/sizeof(*han)-1+27)/28);
        default:return 0;
    }
}
// Network aliases retain BO1's portable character set. Do not silently fold
// diacritics or turn a non-Latin nickname into a different network identity.
static wchar_t alternate(Language lang,int slot,bool upper,bool symbols){
    const wchar_t *lo=nullptr,*hi=nullptr;
    if(!symbols){
        switch(lang){
            case Language::Russian:lo=L"\u0439\u0446\u0443\u043a\u0435\u043d\u0433\u0448\u0449\u0437\u0444\u044b\u0432\u0430\u043f\u0440\u043e\u043b\u0434\u0436\u044f\u0447\u0441\u043c\u0438\u0442\u044c\u0431\u044e\u044d";hi=L"\u0419\u0426\u0423\u041a\u0415\u041d\u0413\u0428\u0429\u0417\u0424\u042b\u0412\u0410\u041f\u0420\u041e\u041b\u0414\u0416\u042f\u0427\u0421\u041c\u0418\u0422\u042c\u0411\u042e\u042d";break;
            case Language::Ukrainian:lo=L"\u0439\u0446\u0443\u043a\u0435\u043d\u0433\u0448\u0449\u0437\u0444\u0456\u0432\u0430\u043f\u0440\u043e\u043b\u0434\u0436\u044f\u0447\u0441\u043c\u0438\u0442\u044c\u0431\u044e\u0454";hi=L"\u0419\u0426\u0423\u041a\u0415\u041d\u0413\u0428\u0429\u0417\u0424\u0406\u0412\u0410\u041f\u0420\u041e\u041b\u0414\u0416\u042f\u0427\u0421\u041c\u0418\u0422\u042c\u0411\u042e\u0404";break;
            case Language::Turkish:lo=L"qwertyu\u0131opasdfghjkl\u015fzxcvbnm\u00f6\u00e7i";hi=L"QWERTYUIOPASDFGHJKL\u015eZXCVBNM\u00d6\u00c7\u0130";break;
            case Language::Portuguese:return slot==19?(upper?L'\u00c7':L'\u00e7'):0;
            default:return 0;
        }
    }else{
        switch(lang){
            case Language::Polish:lo=L"\u0105\u0107\u0119\u0142\u0144\u00f3\u015b\u017a\u017c";hi=L"\u0104\u0106\u0118\u0141\u0143\u00d3\u015a\u0179\u017b";break;
            case Language::Turkish:lo=L"\u0131\u011f\u00fc\u015f\u00f6\u00e7i";hi=L"I\u011e\u00dc\u015e\u00d6\u00c7\u0130";break;
            case Language::Russian:lo=L"\u0451\u0445\u044a";hi=L"\u0401\u0425\u042a";break;
            case Language::Ukrainian:lo=L"\u0491\u0457\u0445'";hi=L"\u0490\u0407\u0425'";break;
            case Language::French:lo=L"\u00e1\u00e9\u00e8\u00ea\u00eb\u00e0\u00e2\u00e7\u00ee\u00ef\u00f4\u00f9\u00fb\u00fc\u0153\u00e6\u00ff";hi=L"\u00c1\u00c9\u00c8\u00ca\u00cb\u00c0\u00c2\u00c7\u00ce\u00cf\u00d4\u00d9\u00db\u00dc\u0152\u00c6\u0178";break;
            case Language::Italian:lo=L"\u00e0\u00e8\u00e9\u00ec\u00f2\u00f9";hi=L"\u00c0\u00c8\u00c9\u00cc\u00d2\u00d9";break;
            case Language::Portuguese:lo=L"\u00e1\u00e0\u00e2\u00e3\u00e7\u00e9\u00ea\u00ed\u00f3\u00f4\u00f5\u00fa\u00fc";hi=L"\u00c1\u00c0\u00c2\u00c3\u00c7\u00c9\u00ca\u00cd\u00d3\u00d4\u00d5\u00da\u00dc";break;
            default:return 0;
        }
    }
    for(int i=0;i<slot;++i)if(!lo[i])return 0;
    return upper?hi[slot]:lo[slot];
}
