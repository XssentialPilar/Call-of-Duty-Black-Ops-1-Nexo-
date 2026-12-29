#pragma once
#include "bo1_images.h"

// A failed integrity check rules out loading any external localization
// module. Only these recovery messages live in the host image.
namespace NexoStartup {
struct Messages {
    const char *game;
    LANGID windows;
    const wchar_t *integrity,*startup;
};
inline constexpr Messages translations[]={
    {"english",LANG_ENGLISH,
        L"Unable to verify the NEXO libraries. Close the game and repair the installation with the installer for this version.",
        L"Unable to load the game. Check the original game files and use the NEXO installer to repair the installation."},
    {"spanish-419",LANG_SPANISH,
        L"No se pudieron verificar las bibliotecas de NEXO. Cierra el juego y repara la instalación con el instalador de esta versión.",
        L"No se pudo cargar el juego. Verifica los archivos originales del juego y repara la instalación con el instalador de NEXO."},
    {"french",LANG_FRENCH,
        L"Impossible de vérifier les bibliothèques de NEXO. Fermez le jeu et réparez l’installation avec le programme d’installation de cette version.",
        L"Impossible de charger le jeu. Vérifiez les fichiers d’origine du jeu et réparez l’installation avec le programme d’installation de NEXO."},
    {"german",LANG_GERMAN,
        L"Die NEXO-Bibliotheken konnten nicht überprüft werden. Schließe das Spiel und repariere die Installation mit dem Installationsprogramm für diese Version.",
        L"Das Spiel konnte nicht geladen werden. Überprüfe die Originaldateien des Spiels und repariere die Installation mit dem NEXO-Installationsprogramm."},
    {"italian",LANG_ITALIAN,
        L"Impossibile verificare le librerie di NEXO. Chiudi il gioco e ripara l’installazione con il programma di installazione di questa versione.",
        L"Impossibile caricare il gioco. Verifica i file originali del gioco e ripara l’installazione con il programma di installazione di NEXO."},
    {"pt-BR",LANG_PORTUGUESE,
        L"Não foi possível verificar as bibliotecas do NEXO. Feche o jogo e repare a instalação com o instalador desta versão.",
        L"Não foi possível carregar o jogo. Verifique os arquivos originais do jogo e repare a instalação com o instalador do NEXO."},
    {"nl",LANG_DUTCH,
        L"De NEXO-bibliotheken konden niet worden gecontroleerd. Sluit de game en herstel de installatie met het installatieprogramma voor deze versie.",
        L"De game kon niet worden geladen. Controleer de originele gamebestanden en herstel de installatie met het installatieprogramma van NEXO."},
    {"tr",LANG_TURKISH,
        L"NEXO kitaplıkları doğrulanamadı. Oyunu kapat ve bu sürümün yükleyicisini kullanarak kurulumu onar.",
        L"Oyun yüklenemedi. Orijinal oyun dosyalarını doğrula ve NEXO yükleyicisini kullanarak kurulumu onar."},
    {"polish",LANG_POLISH,
        L"Nie udało się zweryfikować bibliotek NEXO. Zamknij grę i napraw instalację za pomocą instalatora tej wersji.",
        L"Nie udało się wczytać gry. Sprawdź oryginalne pliki gry i napraw instalację za pomocą instalatora NEXO."},
    {"russian",LANG_RUSSIAN,
        L"Не удалось проверить библиотеки NEXO. Закройте игру и восстановите установку с помощью установщика этой версии.",
        L"Не удалось загрузить игру. Проверьте исходные файлы игры и восстановите установку с помощью установщика NEXO."},
    {"uk",LANG_UKRAINIAN,
        L"Не вдалося перевірити бібліотеки NEXO. Закрийте гру та відновіть інсталяцію за допомогою інсталятора цієї версії.",
        L"Не вдалося завантажити гру. Перевірте оригінальні файли гри та відновіть інсталяцію за допомогою інсталятора NEXO."},
    {"korean",LANG_KOREAN,
        L"NEXO 라이브러리를 확인할 수 없습니다. 게임을 종료하고 이 버전의 설치 프로그램으로 복구하세요.",
        L"게임을 불러올 수 없습니다. 게임 원본 파일을 확인한 후 NEXO 설치 프로그램으로 복구하세요."},
    {"japanese",LANG_JAPANESE,
        L"NEXO のライブラリを検証できませんでした。ゲームを終了し、このバージョンのインストーラーで修復してください。",
        L"ゲームを読み込めませんでした。ゲームの元のファイルを確認し、NEXO のインストーラーで修復してください。"},
    {"zh-CN",LANG_CHINESE,
        L"无法验证 NEXO 库文件。请关闭游戏，使用此版本的安装程序进行修复。",
        L"无法加载游戏。请检查游戏原始文件，再使用 NEXO 安装程序进行修复。"}
};

inline const Messages &select(const char *game,LANGID ui){
    if(!_stricmp(game,"spanish"))game="spanish-419";
    else if(!_stricmp(game,"frenchcan"))game="french";
    else if(!_stricmp(game,"austrian"))game="german";
    else if(!_stricmp(game,"british"))game="english";
    else if(!_stricmp(game,"fulljap"))game="japanese";
    for(const auto &m:translations)if(!_stricmp(game,m.game))return m;
    for(const auto &m:translations)if(m.windows==PRIMARYLANGID(ui))return m;
    return translations[0];
}
inline const Messages &recovery(){
    // Read just the T5 header after setting the game root. The file cannot
    // provide a string to display, a format string or a path to a resource.
    NexoImages::PinnedPath file;
    char header[40]{};
    DWORD bytes=0;
    auto ui=GetUserDefaultUILanguage();
    if(file.open(L"localization.txt",false) && ReadFile(file.get(),header,sizeof header-1,&bytes,nullptr)){
        auto *name=header+(std::memcmp(header,"\xef\xbb\xbf",3)==0?3:0);
        auto *end=std::strpbrk(name,"\r\n");
        if(end)*end=0;
        if(end || bytes<sizeof header-1)return select(name,ui);
    }
    return select("",ui);
}
}
