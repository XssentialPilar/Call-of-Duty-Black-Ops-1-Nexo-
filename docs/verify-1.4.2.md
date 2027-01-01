# NEXO BO1 · 1.4.2-s2

[Español](#español) · [English](#english) · [SHA-256](#sha-256) · [GitHub Release](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/tag/v1.4.2)

## Español

**Comprueba la descarga antes de abrirla.** Usa la página de [XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-). El instalador anterior y el actualizado se llaman igual. Solo el segundo usa el protocolo `1.4.2-s2`. Ambos carecen de firma de editor. La etiqueta `v1.4.2` está protegida. La [inmutabilidad de los archivos publicados](https://docs.github.com/en/code-security/how-tos/secure-your-supply-chain/establish-provenance-and-integrity/prevent-release-changes) se aplica a lanzamientos futuros.

Abre PowerShell en la carpeta de descarga y ejecuta este comando. Funciona aunque Windows bloquee los scripts.

```powershell
Get-FileHash -Algorithm SHA256 -LiteralPath '.\Nexo-BO1-1.4.2.exe' | Select-Object -ExpandProperty Hash
```

Compara los **64 caracteres** con la primera fila de la [tabla](#sha-256). Si hay diferencias o no puedes completar la lectura, deja el archivo cerrado. Descarga otra copia desde la publicación del proyecto. Evita los verificadores y las listas de huellas que te envíen junto con una copia dudosa.

### Verificar una instalación

Cierra el juego. Puedes usar el mismo comando con cada ruta de la tabla. La fila `Launcher` corresponde a `NexoBO1.exe` en Steam o al ejecutable que seleccionaste al instalar el parche en otras copias. No compares el `BlackOps.exe` original de Steam con esa fila.

El [verificador opcional](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/a331ea06ff9ac51396da31885ba044098d4e8d2e/tools/Verify-NexoBO1.ps1) automatiza la comparación. Descarga el archivo desde ese commit con **Download raw file** y verifica antes su propia huella con `Get-FileHash`. Si tu equipo permite ejecutar scripts, usa uno de los [comandos de comprobación](#powershell). Mantén la política de Windows. La herramienta solo lee los archivos indicados y funciona sin conexión.

- **MATCH** indica coincidencia de los archivos comprobados. No prueba qué ejecuta otro jugador.
- **OLD** identifica el instalador de la primera 1.4.2. Actualiza todas las PC antes de jugar en red.
- **MISMATCH** o **INCOMPLETE** indican diferencias o una comprobación incompleta. Comprueba la ruta y usa **Reparar** con un instalador verificado si corresponde. Una compilación propia también puede dar una huella distinta.

### Proteger la sala

Un nombre, una captura de pantalla o una versión coincidente no demuestran la identidad del anfitrión. Para conservar el control, crea tú la sala en una PC de confianza. Comparte la invitación en privado y envía la contraseña por separado. Cuando estén todos, usa **F1 → Bloquear sala**. Si expulsas a alguien, comparte el nuevo enlace solo con los jugadores previstos. Para evitar la conexión directa, elige **Solo ruta privada** antes de entrar. [Alcance y límites de los controles del anfitrión](seguridad-online-s2.md).

## English

**Check before opening.** Start at [XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-). Both 1.4.2 installers have the same filename. Only the updated one uses `1.4.2-s2`. Neither has a publisher signature. The `v1.4.2` tag is protected. [Release immutability](https://docs.github.com/en/code-security/how-tos/secure-your-supply-chain/establish-provenance-and-integrity/prevent-release-changes) applies to future releases. Run the following in your downloads folder, even if scripts are disabled.

```powershell
Get-FileHash -Algorithm SHA256 -LiteralPath '.\Nexo-BO1-1.4.2.exe' | Select-Object -ExpandProperty Hash
```

Compare **all 64 characters** with the first row [below](#sha-256). If the file differs or cannot be read, keep it closed and download a fresh copy from the project release. Do not rely on checksums or tools bundled with an untrusted copy.

Close the game to check the installation. Repeat the same command with each file in the table. For `Launcher` use `NexoBO1.exe` in a Steam library or the launcher you selected for a separate installation. Steam's original `BlackOps.exe` has a different purpose.

For automated checks, use **Download raw file** on the [pinned verifier](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/a331ea06ff9ac51396da31885ba044098d4e8d2e/tools/Verify-NexoBO1.ps1). First check the script's own hash using `Get-FileHash`. Use one of the examples below if your PC allows scripts. Keep Windows policy in place. The tool reads local files offline.

- **MATCH** covers only the listed files. It cannot identify a remote player's software.
- **OLD** identifies the first 1.4.2 installer. Update every PC before playing together.
- **MISMATCH** or **INCOMPLETE** means different bytes or an incomplete check. Confirm the path and use **Repair** from a verified installer if needed. Local builds may differ too.

To retain authority over the game, host on a trusted PC. Share the link privately and send a unique password separately. Use **F1 → Lock Room** once everyone joins. Only send replacement links to intended guests. Select **Private Route Only** before connecting to avoid a direct link. [Room privacy and service limits](play.md#network-options-and-privacy).

## PowerShell

Elige un comando y adapta la ruta al archivo que quieras comprobar. / Pick one command and substitute your actual file path.

```powershell
.\Verify-NexoBO1.ps1 -Installer '.\Nexo-BO1-1.4.2.exe'
.\Verify-NexoBO1.ps1 -Launcher 'C:\Games\Black Ops\NexoBO1.exe'
```

| Code | Result |
| ---: | --- |
| 0 | MATCH |
| 1 | MISMATCH |
| 2 | INCOMPLETE / Invalid arguments |
| 3 | OLD |

## SHA-256

[1.4.2-s2 · 5728f43](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/tree/5728f43653a5ce65ec54b372248e4ea39e4722f5) · [Verifier · a331ea0](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/blob/a331ea06ff9ac51396da31885ba044098d4e8d2e/tools/Verify-NexoBO1.ps1)

| Archivo / File | SHA-256 |
| --- | --- |
| `Nexo-BO1-1.4.2.exe` | `9DBA59A15AD6DE23B4A73A5797588F41A5AE721798057526FD028CE58DC21CE0` |
| `Verify-NexoBO1.ps1` | `A0F0294A9A427AB97B5498D9A89FBBB9D8EAAA692DED87A1AA300B3A96CAAE85` |
| `Launcher` | `D7E865B1416D23913C0379CF2A3C3F945C2DB414DC91BFC6C2F0D727A06268FE` |
| `NexoBO1\BO1-Languages.dll` | `07B5FE70DCADE161BEB982BC530135B7602C6287F6490886F63C7E77B25093D0` |
| `NexoBO1\BO1-Multiplayer.dll` | `2BCDB2056959C105EB29D76BF53FFBA6DE37D9BF1B78D90B097FB5BAAEB20B64` |
| `NexoBO1\BO1-Pads\SDL3.dll` | `2AEE8BC9B9DC4FDB00890013AB872DBDD4F04C2C474F9D6F96C116835D0D6EF8` |
| `NexoBO1\BO1-Story.dll` | `693D1D1B72ABF06AE46A9F4A540C6C327A5166C696D8D55774DE8D69D303E37A` |
| `NexoBO1\msvcp140.dll` | `F0CDA2A0CF1FE6FBBF579B9098462329D3AAA7513A207AF2E0F33B01456E388A` |
| `NexoBO1\steam_api.dll` | `FDAFB7C65EC7D4182B42BF92CC8671C68E4DC547CC6E613899D2618A47EB65DA` |
| `NexoBO1\vcruntime140.dll` | `2FA6EFC053203460A23D3A25158F227D895D2DADC63ACC1A372DA97C3A4281C3` |

El alcance de `-Launcher` se limita al lanzador y a siete DLL privadas. Quedan fuera los archivos originales del juego, otros complementos, las partidas guardadas y la memoria del proceso. [GPLv3](../LICENSE) permite distribuir modificaciones cumpliendo sus condiciones. Una compilación de terceros no representa una publicación de este proyecto.

`-Launcher` checks the launcher and seven private DLLs. It does not cover original game files, other add-ons, saves or process memory. [GPLv3](../LICENSE) permits redistribution of modifications under its terms. Third-party builds are independent of this project's releases.
