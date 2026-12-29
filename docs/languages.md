[NEXO BO1](../README.md) / [Installation](install.md) / Languages

# Choose your game languages

**Installer language** changes the setup window. **Game languages** chooses the translations to install. In the game, **Settings → Language** lets you switch voices, menu text and subtitles separately.

## Game language packs

1. Select the original game executable. Open **Game languages** and review the suggested selection. It can include your Windows language and packs found on this PC.
2. Check the optional languages you want. Each choice covers translated menus and subtitles. NEXO includes its English base. Your installed game supplies the original English text and voice recordings where available.
3. Select **Apply selection** and complete [installation](install.md#choose-game-language-packs). To add a language later, repeat these steps. Unchecking a pack leaves its existing files in place.

[![The Game languages panel in the Windows installer](media/v140/en-packs.png)](media/v140/en-packs.png)

The 13 optional translations are **Latin American Spanish, French, German, Italian, Brazilian Portuguese, Dutch, Turkish, Polish, Russian, Ukrainian, Korean, Japanese and Simplified Chinese**. Translation quality varies, particularly in dialogue. The [validation report](validacion-1.4.0.md#alcance-de-la-traducción) distinguishes text coverage from individual language review.

### Original game content

The installer checks original interface and subtitle tracks separately. An original French menu can coexist with NEXO French subtitles if the original dialogue text is missing. NEXO adds text for its own controls when an original interface is present.

The original PC languages recognized here are English, Spanish from Spain, French, Italian, German, Russian, Polish and Japanese. Spanish from Spain requires the original files. Latin American Spanish is a separate option, identified by `es-419` in the package and `spanish-419` in the game settings. You can keep both.

### Switch languages while playing

Leave the match and lobby, then open **Settings → Language**. Highlight a row and move left or right. The example shows Latin American Spanish menus with English dialogue audio and English subtitles.

[![Game text set to Español Latino while voices and subtitles remain English](media/v140/language-es-419.png)](media/v140/language-es-419.png)

| Row | Available choices |
| --- | --- |
| Voices | Installed game voice banks. NEXO supplies no dubbed audio. |
| Game Text | Original menus and NEXO translations available on this PC. |
| Subtitles | Original and translated dialogue text. Enable **Settings → Game → Subtitles** to see it. |

The row label identifies the current track as **Original** or **NEXO**. The choices apply to the game on this PC, including all local split-screen players. [Saving and switching tracks](play.md#language).

## Troubleshooting

- **No arrows** means only one choice is available for that track. Installing more menu languages will not add voices.
- **Missing or corrupted translation.** Close the game, choose the same executable in setup and check that language again. Run installation or repair. If original content is missing, use your game platform’s repair option for that content.
- **Cannot save.** Check write access to the game folder and `localization.txt`. Keep the backup beside it.
- **Incorrect wording.** Report the language, menu or mission, exact line and suggested wording. Omit account details, invitations and passwords from screenshots.

## Installer button guide

Setup uses your Windows display language when available and falls back to English. You can switch languages in the installer. The Windows file picker and permission prompts follow system settings.

| Language | Game languages | Apply selection | Install | Repair | Restore |
| --- | --- | --- | --- | --- | --- |
| Deutsch | Spielsprachen | Auswahl anwenden | Nexo installieren | Reparieren | Wiederherstellen |
| English | Game languages | Apply selection | Install Nexo | Repair | Restore |
| Español Latino | Idiomas del juego | Aplicar selección | Instalar NEXO | Reparar | Restaurar |
| Français | Langues du jeu | Appliquer la sélection | Installer Nexo | Réparer | Restaurer |
| Italiano | Lingue del gioco | Applica selezione | Installa Nexo | Ripara | Ripristina |
| 日本語 | ゲームの言語 | 選択を適用 | Nexo をインストール | 修復 | 復元 |
| 한국어 | 게임 언어 | 선택 적용 | Nexo 설치 | 복구 | 복원 |
| Nederlands | Speltalen | Selectie toepassen | Nexo installeren | Repareren | Herstellen |
| Polski | Języki gry | Zastosuj wybór | Zainstaluj Nexo | Napraw | Przywróć |
| Português (Brasil) | Idiomas do jogo | Aplicar seleção | Instalar Nexo | Reparar | Restaurar |
| Русский | Языки игры | Применить выбор | Установить Nexo | Исправить | Восстановить |
| Türkçe | Oyun dilleri | Seçimi uygula | Nexo’yu yükle | Onar | Geri yükle |
| Українська | Мови гри | Застосувати вибір | Встановити Nexo | Виправити | Відновити |
| 简体中文 | 游戏语言 | 应用选择 | 安装 Nexo | 修复 | 还原 |

[Install or restore](install.md) · [Translation files](../engine/text) · [Report a translation issue](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/issues/new/choose)
