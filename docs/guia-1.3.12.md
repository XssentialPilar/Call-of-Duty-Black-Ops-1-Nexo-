[NEXO BO1](../README.md) / [Galería](gallery.md) / [Pruebas de esta versión](validation-1.3.12.md)

# NEXO BO1 1.3.12 para Windows

Juega **Call of Duty: Black Ops (2010)** en pantalla dividida, por LAN o en una sala privada de NEXO Online P2P. Necesitas tu propia copia funcional del juego para PC y los mapas que quieras usar. La campaña es para un solo jugador.

**[Descargar instalador](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.3.12/Nexo-BO1-1.3.12.exe)** · [ZIP manual](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.3.12/Nexo-BO1-1.3.12-Manual.zip) · [Sumas SHA-256](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.3.12/SHA256SUMS.txt)

## Instalar o actualizar

1. Cierra el juego. Respalda la carpeta completa `%LOCALAPPDATA%\BO1 Local` y conserva el perfil de Windows. La protección de partidas y estadísticas puede requerir la misma cuenta y el mismo equipo.
2. Descarga **un solo paquete** y `SHA256SUMS.txt`. En PowerShell, usa `Get-FileHash -Algorithm SHA256` seguido del nombre del archivo descargado. Compara el resultado con la línea correspondiente en `SHA256SUMS.txt`. Si difieren, detente y vuelve a descargar el paquete.
3. **Con el instalador**, elige **Español** y pulsa **Seleccionar ejecutable…**. Busca `BlackOps.exe` en el selector de Windows y verifica la ruta antes de pulsar **Instalar NEXO**. En una biblioteca de Steam, inicia `NexoBO1.exe` desde la carpeta del juego. En las demás instalaciones compatibles, usa tu acceso directo habitual.
4. **Si elegiste el ZIP en su lugar**, extrae `NEXO-BO1.exe` y la carpeta completa `NexoBO1` junto al `BlackOps.exe` original en una copia limpia. Abre `NEXO-BO1.exe`. No reemplaces el ejecutable original ni mezcles el ZIP con una instalación administrada por el instalador.

**Para jugar en red, todos deben usar 1.3.12.** Crea una sala nueva y comparte otro enlace después de actualizar. Las invitaciones y salas LAN de versiones anteriores son incompatibles, incluso al entrar por IP.

[![Instalador en español con la opción de seleccionar el ejecutable](media/v1312/es.png)](media/v1312/es.png)

Para reparar o restaurar una copia instalada con el programa, ciérrala y vuelve a seleccionar la misma ruta desde la misma cuenta de Windows. **Reparar** comprueba los archivos y reemplaza los que falten o estén dañados. **Restaurar** recupera la copia de respaldo correspondiente. [Detalles de instalación](install.md).

## Pantalla dividida

Abre **Split Screen** en Multijugador o en el televisor de Zombis. Cada invitado se une con un mando distinto y elige su perfil. Cambia de perfil con **Tab**, **X** en Xbox o **Cuadrado** en PlayStation. El anfitrión selecciona el mapa y pulsa **Start Match**.

| Multijugador · Cuatro vistas en Nuketown | Zombis · Tres vistas en Kino der Toten |
| :---: | :---: |
| [![Cuatro cámaras con indicadores independientes](media/v1312/nuketown-four.png)](media/v1312/nuketown-four.png) | [![Tres jugadores locales y un invitado en red](media/v1312/kino-three.png)](media/v1312/kino-three.png) |

## Elegir mando y teclado

Entra a **Settings → Controls → Gamepad** para ajustar sensibilidad, vibración y distribución. En **Controller Layout**, presiona un botón del mando que quieras configurar y revisa su puerto. **F3** aplica los iconos del modelo elegido. **F4** vuelve a la detección automática en ese puerto. Puedes explorar la guía sin conectar un mando.

| Mando | Seleccionar | Volver |
| --- | --- | --- |
| Xbox o Steam | A | B |
| PlayStation | Cruz | Círculo |
| Nintendo | B | A |

En el teclado en pantalla, **@#** cambia a símbolos y **ABC** vuelve a las letras. [Guía de mandos](controllers.md) · [Capturas del menú](gallery.md#controllers).

## LAN Party

Abre **Multiplayer → Local → LAN Party** o elige **LAN Party** en el televisor de Zombis. El anfitrión pulsa **Create Match**, elige el mapa y agrega a los jugadores locales. Los invitados usan **Find Match** o **Join by IP** para una sala oculta. Los puestos locales cuentan dentro del límite de 18 jugadores en Multijugador o cuatro en Zombis.

Cuando el anfitrión inicie la partida, selecciona **Join Match**. Si quieren jugar otra, el anfitrión debe mantener la sala abierta. [Guía de LAN](lan-party.md) · [Seguridad y límites de LAN](seguridad-lan.md).

## Online P2P de NEXO

Elige **Play** en Multijugador u **Online** en Zombis. Todos deben tener el mapa y elegir el mismo modo. Las salas de NEXO funcionan sin una cuenta de Plutonium.

1. **Anfitrión** — Entra en **Host Match → Create Lobby**. Puedes esperar solo en la sala. Para agregar una contraseña, usa **Party Privacy**.
2. **Invitación** — Pulsa **F1 → Copy Room Link**. Espera la confirmación de copia y comparte el mismo enlace en privado. Puedes copiarlo otra vez, seleccionar **Link Lifetime → No expiry** mientras la sala siga abierta o generar otro con **Generate New Link**. El enlace nuevo reemplaza al anterior y quienes ya entraron siguen jugando.
3. **Invitados** — Copien el enlace completo y seleccionen **Join by Link → Paste Link**. Escriban la contraseña solo si se solicita. Esperen a que aparezca la lista de jugadores. El anfitrión puede iniciar con al menos otro jugador humano. Los invitados pulsan **Join Match**.

| Anfitrión | Invitado |
| :---: | :---: |
| [![Crear una sala desde Host Match](media/v1312/online-host.png)](media/v1312/online-host.png) | [![Entrar por enlace desde Join by Link](media/v1312/online-join.png)](media/v1312/online-join.png) |

El primer intento dura hasta 30 segundos. Si el anfitrión no responde, el segundo puede durar hasta 90 segundos. Puedes cancelar en cualquier momento. La vigencia de la invitación solo limita las nuevas entradas. La partida depende de la conexión, las reglas elegidas y que el anfitrión permanezca disponible.

### Privacidad y TURN opcional

**Automatic** permite conexión directa, el puente itty.ws y un retransmisor TURN si ya tienes acceso autorizado. Cada conexión se evalúa por separado. Una ruta directa puede revelar tu dirección al otro extremo. Si usas TURN, configura los datos del proveedor en **TURN…** en el instalador. El paquete no incluye una cuenta.

Si prefieres evitar la ruta directa, elijan **Settings → Player → Online Route → Bridge Only** en ambas PC antes de crear el enlace. El puente ve las direcciones y metadatos del tráfico. Si falla, esta opción no pasa a una conexión directa. Los servicios externos pueden imponer límites. Mantén el enlace en privado y envía la contraseña por separado. [Más sobre conexión y privacidad](play.md#network-options-and-privacy).

## Bots y perfiles

El fondo que elegiste en **Playercard** se conserva en la tarjeta completa. En la [sala](media/v1312/online-lobby.png) verás el rango, la insignia y el emblema. En el [marcador](media/v1312/scoreboard.png) el nombre queda sobre la franja del equipo. Si aún no se recibió un rango, ese espacio puede quedar vacío unos instantes.

En Multijugador, el anfitrión abre **Edit Game Options → Bot Settings**. Elige los bots aliados y enemigos o una cantidad única en Todos contra todos. Cero desactiva el grupo. Al comenzar, los jugadores humanos tienen prioridad. En Zombis, los [acompañantes de IA](solo-survivors.md) están disponibles en Solo.

**Settings → Player** muestra los récords de cada perfil por separado para Multijugador y Zombis. Una partida terminada queda registrada en las estadísticas del perfil. Para reanudar la campaña, usa **Campaign → Resume Game** con tu cuenta de Windows. El juego comprueba el último punto guardado y su respaldo.

**Local Replays** está activado de forma predeterminada en Multijugador. Puedes desactivarlo antes de entrar en una sala. La grabación guarda la vista del primer jugador de esa PC en `%LOCALAPPDATA%\BO1 Local\demos`. Para verla, abre la consola desde el menú principal de Multijugador y escribe `demo <nombre>` con el nombre de tu propia grabación sin la extensión `.dm_7`. La grabación puede terminar antes que la partida si queda poco espacio o el archivo alcanza su límite. Zombis no tiene esta opción.

## Imagen y sonido

En **Settings → Graphics → Anti-Aliasing**, selecciona el nivel de SMAA. **Sharpness** ajusta la nitidez en T2x y 4x. Elige **Motion Blur** y ajusta **Blur Strength** por separado. Pulsa **Apply**. [Ver los controles](gallery.md#graphics) · [Audio de Windows y límites por dispositivo](windows-audio.md).

[Guía completa en inglés](play.md) · [Volver al proyecto](../README.md)
