[Nexo BO1](../README.md) / Credits and notices

# Credits and notices

Nexo BO1 is a community project by [XssentialPilar](https://github.com/XssentialPilar). Its Windows integration includes shared settings, local input routing, interface work, controller support, recovery fixes and the installer. Parts of the controller and profile code were adapted from the author's MW3 local split-screen work.

## Engine

Nexo builds on [HDErick/OpenBLOPS-NX at f4231e4](https://github.com/HDErick/OpenBLOPS-NX/tree/f4231e41fcef1cb565462d90a49d83ef75195a62). The [upstream project notes](../engine/UPSTREAM.md) credit HDErick, NaGaa95, SwagSoftware, femboyvalve, Chansey, xsaja, StevensND and ToeKnee. See the [GPL-3.0 license](../LICENSE) and the [build instructions](build.md) for the engine source and modifications.

## Input and artwork

- [SDL 3.4.22](https://github.com/libsdl-org/SDL/tree/release-3.4.22) supplies controller input. [SDL notice](../assets/BO1-Pads/SDL-LICENSE.txt).
- The [SDL GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB/tree/7593c5fe37f730b9a0dba7f60e1cb2d22ee6e4de) supplies community mappings. [Mapping notice](../assets/BO1-Pads/DB-LICENSE.txt).
- [Kenney Input Prompts](https://kenney.nl/assets/input-prompts) 1.5A, CC0. [Original notice](../assets/BO1-Pads/DIAGRAMS-LICENSE.txt).
- The pre-existing controller illustrations were prepared with OpenAI image tools using supplied screenshots and the references below. They are transparent front views with light and color adjustments. Adaptations of CC BY-SA sources are offered under [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/). [Original artwork notes](../assets/BO1-Pads/CREDITOS.txt).

| Diagram | Reference and credit | Source terms |
| --- | --- | --- |
| Xbox 360 | Controller guide supplied by the project author | Supplied reference |
| Xbox One | [Evan-Amos](https://commons.wikimedia.org/wiki/File:Microsoft-Xbox-One-controller.jpg) | Public domain |
| Xbox Series | [uKER](https://commons.wikimedia.org/wiki/File:Xbox_Series_Controller_Carbon_Black.jpg) | CC BY-SA 4.0 |
| DualShock 3 | [Tillion_23](https://commons.wikimedia.org/wiki/File:PlayStation_3_DualShock_3_Controller_\(53279128907\).jpg) | CC0 1.0 |
| DualShock 4 and V2 | [ITEagle Europe – Sebastiaan Broekhoven](https://commons.wikimedia.org/wiki/File:Sony_DualShock_4_wireless_controller_for_PlayStation_4_\(black\)_-_top_view.jpg) | CC BY-SA 4.0 |
| DualSense | [Chris Woodrich](https://commons.wikimedia.org/wiki/File:Playstation_5_DualSense_controller_in_Midnight_Black%2C_2026-02-07_\(front\).jpg) | CC BY-SA 4.0 |
| DualSense Edge | [Sonson2](https://commons.wikimedia.org/wiki/File:DualSense_Edge_Controller.jpg) | CC0 1.0 |

The [gallery](gallery.md) shows captures of NEXO and the installer. The four HUD designs use player-supplied screenshots as references. [SVG and PNG files](../engine/overlay/src/win32/bo1_hud) · [HUD generator](../tools/art/hud.cjs) · [Localized revive markers](../engine/artwork/waypoints/build.py).

See the [Wii U illustration credits and CC BY-SA terms](controller-notices.txt). Nintendo and Steam diagrams and input prompts are included with the [controller assets](../assets/BO1-Pads) and [artwork generator](../tools/art/controllers.cjs).

## Text and fonts

NEXO uses glyphs from [Roboto Condensed](roboto-condensed-OFL.txt) and [Noto CJK](noto-cjk-OFL.txt). The [language packs](languages.md) include machine-assisted translations with subsequent editorial corrections. Review is ongoing. Original game files and voice recordings come from the player's installation.

## Native libraries

The package includes notices for [wolfSSL 5.9.6](https://github.com/wolfSSL/wolfssl/releases/tag/v5.9.6-stable) under GPLv3, [Mbed TLS 4.1.2](https://github.com/Mbed-TLS/mbedtls/releases/tag/mbedtls-4.1.2) and [TF-PSA-Crypto 1.1.2](https://github.com/Mbed-TLS/TF-PSA-Crypto/releases/tag/tf-psa-crypto-1.1.2). See the [pinned library build](../tools/prepare_dtls.py). It also includes [libjuice 1.7.6](https://github.com/paullouisageneau/libjuice/tree/9924b454794e00237192c799b7d07d9c7b00af2e) under [MPL 2.0](libjuice-MPL-2.0.txt).

## Other components

The installer uses Windows redistributables, legacy Microsoft DirectX setup files and the Steamworks API library. These remain subject to their respective terms. See the [dependency manifest](../installer/dependencies.sha256) for external package inputs. The game, movies, maps, Bink runtime and DLC come from the user's own installation.

Call of Duty and Black Ops are trademarks of their respective owners. Xbox, PlayStation, DualShock, DualSense, Steam and Windows identify supported platforms and hardware. Nexo is an independent fan project. No affiliation or endorsement is implied.
