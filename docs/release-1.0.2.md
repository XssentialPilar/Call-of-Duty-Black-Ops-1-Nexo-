[Nexo BO1](../README.md) / [Release](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/tag/v1.0.2)

# Nexo BO1 1.0.2

**14 December 2026** · Windows installer update

[Download for Windows](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.0.2/Nexo-BO1-1.0.2.exe) · [Verify the download](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/v1.0.2/docs/install.md#verify-the-download) · [All languages](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/v1.0.2/docs/languages.md)

[![Installer showing language selection and game detection](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/raw/v1.0.2/docs/media/installer.webp)](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/v1.0.2/docs/languages.md)

## What changed

The offline installer now opens in the current user's Windows display language when supported. Select another language in the upper right to update the interface immediately. Nexo keeps the selected path and any operation in progress. Each launch reads Windows again.

The 14 choices cover German, English, Spanish, French, Italian, Dutch, Polish, Brazilian Portuguese, Turkish, Russian, Ukrainian, Japanese, Korean and Simplified Chinese. Regional variants share a translation. English is the fallback.

The file browser, installation and restore prompts, progress messages, repair actions and recovery errors all use the selected language. External Windows and Microsoft dialogs follow their own settings.

## For existing players

If you installed the public 1.0.1 release, **there is no need to reinstall the game files**. Keep the new installer for checks, repairs or restoration. Use the same Windows account and game path. Existing backup records are kept in place.

The installer version is 1.0.2. The launcher still reports 1.0.1. The 24 game files match the previous public package byte for byte. Gameplay, controller support, saves and in-game languages are unchanged. See [1.0.1 gameplay coverage](release-1.0.1.md) for the original test results and limitations.

## Verification

| Area | Result |
| --- | --- |
| Translations | Validated 85 entries per language, 1,190 total, with matching keys and format parameters. |
| Interface | Captured the main window, file picker, installation prompt and restore prompt in each language. Checked control sizes, navigation, default cancellation and language changes during a simulated busy state. |
| Language matching | Windows started the installer in Spanish on a system using es-MX. Tested regional variants and unsupported language fallback separately. |
| Installation | A disposable fixture passed install, repeat verification, rollback after an interrupted write, restore, save preservation, locked-file handling and damaged video-library rejection. |
| Distribution | Compared SHA-256 for every file in the game payload with the public 1.0.1 package. |

Checks ran on one Windows PC. Independent native-speaker review of all translations and testing on every Windows version and display scale are still outstanding. [Report a correction](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/v1.0.2/docs/languages.md#screenshots) with the selected language and exact wording.

## Download integrity

The installer is unsigned. Keep Windows security checks enabled. Compare the file with [SHA256SUMS.txt](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.0.2/SHA256SUMS.txt) before opening it.

```text
818727e332efebb3c922179c7279c8afe830e31a403041107285a304bfead6cd  Nexo-BO1-1.0.2.exe
```

[Installation and recovery](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/v1.0.2/docs/install.md) · [Source and validation](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/v1.0.2/docs/build.md#installer-localization) · [Credits](credits.md)
