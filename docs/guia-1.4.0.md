[NEXO BO1](../README.md) / [Galería](gallery.md) / [Pruebas de esta versión](validacion-1.4.0.md)

# NEXO BO1 1.4.0 para Windows

Juega **Call of Duty: Black Ops (2010)** en pantalla dividida, por LAN o en una sala privada de NEXO Online P2P. Necesitas tu propia copia funcional del juego para PC y los mapas que quieras usar. La campaña es para un solo jugador.

**[Descargar instalador](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.4.0/Nexo-BO1-1.4.0.exe)** · [SHA-256 del instalador](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.4.0/SHA256SUMS.txt)

## Instalar o actualizar

1. Cierra el juego. Respalda la carpeta completa `%LOCALAPPDATA%\BO1 Local` y conserva el perfil de Windows. La protección de partidas y estadísticas puede requerir la misma cuenta y el mismo equipo.
2. Descarga `Nexo-BO1-1.4.0.exe` y `SHA256SUMS.txt`. Abre PowerShell en la carpeta de descargas y ejecuta `Get-FileHash -Algorithm SHA256 -LiteralPath .\Nexo-BO1-1.4.0.exe`. Compara el valor de `Hash` con el de `SHA256SUMS.txt`. Si difieren, detente y vuelve a descargar el instalador.
3. Abre el instalador, elige **Español Latino** y pulsa **Seleccionar ejecutable…**. Busca el `BlackOps.exe` original en el selector de Windows.
4. Abre **Idiomas del juego**, marca los paquetes que quieres y pulsa **Aplicar selección**. Verifica la ruta y la cantidad de paquetes antes de confirmar la instalación.
5. En una biblioteca de Steam, inicia `NexoBO1.exe` desde la carpeta del juego. En las demás instalaciones compatibles, usa tu acceso directo habitual.

**Para jugar en red, todos deben usar 1.4.0.** Crea una sala nueva y comparte otro enlace después de actualizar. Las invitaciones y salas LAN de versiones anteriores son incompatibles, incluso al entrar por IP.

[![Instalador en español con la opción de seleccionar el ejecutable](media/v140/es-419.png)](media/v140/es-419.png)

Para reparar o restaurar el juego, ciérralo y abre el instalador desde la misma cuenta de Windows. Selecciona la misma ruta. **Reparar** comprueba los archivos y reemplaza los que falten o estén dañados. **Restaurar** recupera la copia de respaldo correspondiente. [Detalles de instalación](install.md).

## Idiomas del juego

El instalador ofrece **13 traducciones opcionales** con menús y subtítulos. Puedes elegir español latino, francés, italiano, alemán, ruso, polaco, japonés, portugués de Brasil, neerlandés, turco, ucraniano, coreano y chino simplificado. NEXO incluye su interfaz base en inglés. Las voces provienen de tu copia del juego.

[![Selección de idiomas en el instalador](media/v140/es-419-packs.png)](media/v140/es-419-packs.png)

Los textos y subtítulos originales tienen prioridad por separado. El español de España solo aparece si tienes los archivos originales correspondientes. El español latino se identifica como `es-419` en los paquetes y `spanish-419` en la configuración del juego. Ambos pueden convivir.

**Desmarcar todo** omite los paquetes opcionales en esta instalación. Desmarcar un paquete ya instalado conserva sus archivos. Para agregar otro idioma, cierra el juego, vuelve a seleccionar el mismo ejecutable y marca el idioma que quieras instalar.

Sal de la partida y de la sala. Abre **Ajustes → Idioma** y usa izquierda o derecha en la fila que quieras cambiar.

| Opción | Qué permite elegir |
| --- | --- |
| Voces | Diálogos de los bancos de audio instalados. |
| Textos del juego | Idioma de los menús y la interfaz. |
| Subtítulos | Texto de los diálogos y las escenas compatibles. Activa **Ajustes → Juego → Subtítulos** para verlos. |

Una fila sin flechas tiene una sola opción disponible. **Original** indica que el contenido viene de la instalación del juego. **NEXO** identifica el paquete traducido. Las tres opciones se guardan juntas en `localization.txt`. Si aparece un error al guardar, revisa los permisos de esa carpeta.

[![Menús en español latino con voces y subtítulos en inglés](media/v140/language-es-419.png)](media/v140/language-es-419.png)

La revisión de diálogos e interfaces sigue en curso. Si encuentras una traducción incorrecta, indica el idioma, el menú o la misión y la frase exacta. Evita mostrar datos personales o enlaces de sala.

## Pantalla dividida

Los nombres de las opciones de esta guía corresponden al paquete de español latino. En algunas capturas verás los mismos controles en inglés.

Abre **Pantalla dividida** en Multijugador o en el televisor de Zombis. Cada invitado se une con un mando distinto y elige su perfil. Cambia de perfil con **Tab**, **X** en Xbox o **Cuadrado** en PlayStation. El anfitrión selecciona el mapa y pulsa **Iniciar partida**.

| Multijugador · Cuatro vistas en Nuketown | Zombis · Tres vistas en Kino der Toten |
| :---: | :---: |
| [![Cuatro cámaras con indicadores independientes](media/v1312/nuketown-four.png)](media/v1312/nuketown-four.png) | [![Tres jugadores locales y un invitado en red](media/v1312/kino-three.png)](media/v1312/kino-three.png) |

## Elegir mando y teclado

Entra a **Ajustes → Controles → Control** para ajustar sensibilidad, vibración y distribución. En **Distribución del control**, presiona un botón del mando que quieras configurar y revisa su puerto. **F3** aplica los iconos del modelo elegido. **F4** vuelve a la detección automática en ese puerto. Puedes explorar la guía sin conectar un mando.

| Mando | Seleccionar | Volver |
| --- | --- | --- |
| Xbox o Steam | A | B |
| PlayStation | Cruz | Círculo |
| Nintendo | B | A |

En el teclado en pantalla, **@#** cambia a símbolos y **ABC** vuelve a las letras. [Guía de mandos](controllers.md) · [Capturas del menú](gallery.md#controllers).

## LAN Party

Abre **Multijugador → Local → Partida LAN** o elige **Partida LAN** en el televisor de Zombis. El anfitrión pulsa **Crear partida**, elige el mapa y agrega a los jugadores locales. Los invitados usan **Buscar partida** o **Unirse por IP** para una sala oculta. Los puestos locales cuentan dentro del límite de 18 jugadores en Multijugador o cuatro en Zombis.

Cuando el anfitrión inicie la partida, selecciona **Unirse a partida**. Si quieren jugar otra, el anfitrión debe mantener la sala abierta. [Guía de LAN](lan-party.md) · [Seguridad y límites de LAN](seguridad-lan.md).

## Online P2P de NEXO

Elige **Jugar** en Multijugador u **En línea** en Zombis. Todos deben tener el mapa y elegir el mismo modo. Las salas de NEXO funcionan sin una cuenta de Plutonium.

1. **Anfitrión** — Entra en **Crear partida → Crear sala**. Puedes esperar solo en la sala. Para agregar una contraseña, usa **Privacidad del grupo**.
2. **Invitación** — Pulsa **F1 → Copiar enlace de sala**. Espera la confirmación de copia y comparte el mismo enlace en privado. Puedes copiarlo otra vez, seleccionar **Validez del enlace → Sin vencimiento** mientras la sala siga abierta o generar otro con **Generar nuevo enlace**. Al cambiar el enlace, las personas que todavía esperaban entrar necesitan la nueva invitación. Las que ya entraron siguen jugando.
3. **Invitados** — Copien el enlace completo y seleccionen **Unirse por enlace → Pegar enlace**. Escriban la contraseña solo si se solicita. Esperen a que aparezca la lista de jugadores. El anfitrión puede iniciar con al menos otro jugador humano. Los invitados pulsan **Unirse a partida**.

| Anfitrión | Invitado |
| :---: | :---: |
| [![Crear una sala desde Host Match](media/v1312/online-host.png)](media/v1312/online-host.png) | [![Entrar por enlace desde Join by Link](media/v1312/online-join.png)](media/v1312/online-join.png) |

El primer intento dura hasta 30 segundos. Si el anfitrión no responde, el segundo puede durar hasta 90 segundos. Puedes cancelar en cualquier momento. La vigencia de la invitación solo limita las nuevas entradas. La partida depende de la conexión, las reglas elegidas y que el anfitrión permanezca disponible.

### Privacidad y TURN opcional

En **Ajustes → Jugador → Ruta en línea**, la opción **Automática** viene seleccionada para los perfiles nuevos. Permite conexión directa, el puente itty.ws y un retransmisor TURN si ya tienes acceso autorizado. Cada conexión se evalúa por separado. Una ruta directa puede revelar tu dirección al otro extremo. Si usas TURN, configura los datos del proveedor en **TURN…** en el instalador. NEXO no incluye una cuenta TURN.

Si prefieres evitar la ruta directa, elijan **Ajustes → Jugador → Ruta en línea → Solo puente** en ambas PC antes de crear el enlace. El puente ve las direcciones y metadatos del tráfico. Si falla, esta opción no pasa a una conexión directa. Los servicios externos pueden imponer límites. Mantén el enlace en privado y envía la contraseña por separado. [Más sobre conexión y privacidad](play.md#network-options-and-privacy).

## Bots y perfiles

El fondo que elegiste en **Tarjeta de jugador** se conserva en la tarjeta completa. En la [sala](media/v1312/online-lobby.png) verás el rango, la insignia y el emblema. En el [marcador](media/v1312/scoreboard.png) el nombre queda sobre la franja del equipo. Si aún no se recibió un rango, ese espacio puede quedar vacío unos instantes.

En Multijugador, el anfitrión abre **Ajustes de bots** en las opciones de la partida. Elige los bots aliados y enemigos o una cantidad única en Todos contra todos. Cero desactiva el grupo. Al comenzar, los jugadores humanos tienen prioridad. En Zombis, los [acompañantes de IA](solo-survivors.md) están disponibles en Solo.

**Ajustes → Jugador** muestra los récords de cada perfil por separado para Multijugador y Zombis. Una partida terminada queda registrada en las estadísticas del perfil. Para reanudar la campaña, usa **Campaña → Reanudar partida** con tu cuenta de Windows. El juego comprueba el último punto guardado y su respaldo.

En Multijugador puedes ver el rango, los puntos COD y la experiencia. **Desbloquear todo** empieza desactivado. Actívalo antes de entrar a una sala si quieres probar el equipamiento disponible sin aumentar tu rango. Las clases y los récords son individuales en pantalla dividida. El rango y las compras pertenecen al perfil principal de esa PC. Queda pendiente verificar todos los desafíos y recompensas para anfitriones e invitados.

[![Registros de Multijugador y Zombis en el menú Jugador](media/v140/player-es-419.png)](media/v140/player-es-419.png)

La opción **Repeticiones locales** está activada de forma predeterminada en Multijugador. Puedes desactivarla antes de entrar en una sala. La grabación guarda la vista del primer jugador de esa PC en `%LOCALAPPDATA%\BO1 Local\demos`. Para verla, abre la consola desde el menú principal de Multijugador y escribe `demo <nombre>` con el nombre de tu propia grabación sin la extensión `.dm_7`. La grabación puede terminar antes que la partida si queda poco espacio o el archivo alcanza su límite. Zombis no tiene esta opción.

## Imagen y sonido

En **Ajustes → Gráficos**, selecciona el nivel de SMAA. **Nitidez** ajusta la nitidez en T2x y 4x. Elige **Desenfoque de movimiento** y ajusta **Intensidad** por separado. Pulsa **Aplicar**. [Ver los controles](gallery.md#graphics) · [Audio de Windows y límites por dispositivo](windows-audio.md).

[Guía completa en inglés](play.md) · [Volver al proyecto](../README.md)
