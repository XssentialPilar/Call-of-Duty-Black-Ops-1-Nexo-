[NEXO BO1](../README.md) / [Galería](gallery.md) / [Pruebas de esta versión](validacion-1.4.2.md)

# NEXO BO1 1.4.2 para Windows

Juega **Call of Duty: Black Ops (2010)** en pantalla dividida, por LAN o en una sala privada de NEXO Online P2P. Necesitas tu propia copia funcional del juego para PC y los mapas que quieras usar. La campaña es para un solo jugador.

**[Descargar instalador](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.4.2/Nexo-BO1-1.4.2.exe)** · [SHA-256 del instalador](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.4.2/SHA256SUMS.txt)

**Antes de abrir el instalador**, [comprueba su huella y los archivos instalados](verify-1.4.2.md#español). Las dos ediciones de 1.4.2 comparten nombre. Solo la actualización usa `1.4.2-s2`.

## Novedades de la versión 1.4.2

- **Red y Campaña.** LAN y Online usan DTLS 1.3. El anfitrión puede bloquear la sala desde **F1** y el juego comprueba los comandos entrantes. En Campaña ya puedes abrir los documentos de **INTEL** que has recogido.
- **Mapas adicionales.** El selector se actualiza al terminar de instalar un mapa o si deja de estar disponible. En Multijugador, si cambia el orden de la lista, NEXO conserva el mapa elegido por su nombre.
- **Doblajes.** El juego comprueba las voces del juego base y de los escenarios adicionales por separado. Puedes cambiar los subtítulos mientras se verifica un doblaje sin perder la elección de voces.
- **LAN y Online.** Esta versión usa su propio canal de búsqueda de salas y sus propias invitaciones. Actualiza todas las PC antes de jugar en grupo.

[Notas de la versión en inglés](release-1.4.2.md) · [Pruebas y límites](validacion-1.4.2.md)

## Instalar o actualizar

Usa el mismo instalador para instalar NEXO por primera vez o actualizar una versión anterior.

1. Cierra el juego. Respalda la carpeta completa `%LOCALAPPDATA%\BO1 Local` y conserva el perfil de Windows. La protección de partidas y estadísticas puede requerir la misma cuenta y el mismo equipo.
2. Descarga `Nexo-BO1-1.4.2.exe` y `SHA256SUMS.txt`. Abre PowerShell en la carpeta de descargas y ejecuta `Get-FileHash -Algorithm SHA256 -LiteralPath .\Nexo-BO1-1.4.2.exe`. Compara el valor de `Hash` con la [huella de la actualización](verify-1.4.2.md#sha-256) y la de `SHA256SUMS.txt`. Si difieren, detente y vuelve a descargar el instalador.
3. Abre el instalador, elige **Español Latino** y pulsa **Seleccionar ejecutable…**. Busca el `BlackOps.exe` original en el selector de Windows.
4. Abre **Idiomas del juego**, marca los paquetes que quieres y pulsa **Aplicar selección**. Verifica la ruta y la cantidad de paquetes antes de confirmar la instalación.
5. En una biblioteca de Steam, inicia `NexoBO1.exe` desde la carpeta del juego. En las demás instalaciones compatibles, usa tu acceso directo habitual.

**Vuelve a descargar e instalar la actualización en cada PC aunque ya figure 1.4.2.** Si aparece **Reparar**, elige esa opción. Crea otra sala y envía una invitación nueva. Los enlaces actuales comienzan por `nexo-bo1-1.4.2-s2://`. Las salas LAN anteriores también son incompatibles.

[![Instalador en español con la opción de seleccionar el ejecutable](media/v142/es-419.png)](media/v142/es-419.png)

Para reparar o restaurar el juego, ciérralo y abre el instalador desde la misma cuenta de Windows. Selecciona la misma ruta. **Reparar** comprueba los archivos y reemplaza los que falten o estén dañados. **Restaurar** recupera la copia de respaldo correspondiente. [Detalles de instalación](install.md).

## Idiomas del juego

El instalador ofrece **13 traducciones opcionales** con menús y subtítulos. Puedes elegir español latino, francés, italiano, alemán, ruso, polaco, japonés, portugués de Brasil, neerlandés, turco, ucraniano, coreano y chino simplificado. NEXO incluye su interfaz base en inglés. Las voces provienen de tu copia del juego. Para agregar un doblaje, instala los archivos originales de ese idioma en la misma carpeta del juego.

El instalador sugiere paquetes según el idioma y la región de Windows. La primera vez que abres el juego, NEXO busca la mejor coincidencia disponible para cada opción. Por ejemplo, si tu PC usa español de México y solo tienes voces en inglés, puedes empezar con menús y subtítulos en español latino y voces en inglés. Si ya elegiste tus idiomas, NEXO conserva esa selección.

[![Selección de idiomas en el instalador](media/v142/es-419-packs.png)](media/v142/es-419-packs.png)

Los textos y subtítulos originales tienen prioridad por separado. El español de España solo aparece si tienes los archivos originales correspondientes. El español latino se identifica como `es-419` en los paquetes y `spanish-419` en la configuración del juego. Ambos pueden convivir.

**Desmarcar todo** omite los paquetes opcionales en esta instalación. Desmarcar un paquete ya instalado conserva sus archivos. Para agregar otro idioma, cierra el juego, vuelve a seleccionar el mismo ejecutable y marca el idioma que quieras instalar.

Sal de la partida y de la sala. Abre **Ajustes → Idioma** y usa izquierda o derecha en la fila que quieras cambiar.

| Opción | Qué permite elegir |
| --- | --- |
| Voces | Diálogos de los bancos de audio instalados. |
| Textos del juego | Idioma de los menús y la interfaz. |
| Subtítulos | Texto de los diálogos y las escenas compatibles. Activa **Ajustes → Juego → Subtítulos** para verlos. |

Una fila sin flechas tiene una sola opción disponible. Cuando instales voces, espera a que el juego termine de verificarlas en el menú. Si faltan voces de un escenario adicional, ese escenario conserva el audio que se cargó al iniciar el juego. **Original** indica que el contenido viene de la instalación del juego. **NEXO** identifica el paquete traducido. Las tres opciones se guardan juntas en `localization.txt`. Si aparece un error al guardar, revisa los permisos de esa carpeta.

[![Menús y subtítulos en español latino con voces en inglés](media/v141/language-es-419.png)](media/v141/language-es-419.png)

La revisión de diálogos e interfaces sigue en curso. Si encuentras una traducción incorrecta, indica el idioma, el menú o la misión y la frase exacta. Evita mostrar datos personales o enlaces de sala.

## Mapas adicionales

Cada PC necesita los archivos del mapa elegido. NEXO comprueba el mapa, su parche cuando corresponde, los archivos compartidos y los textos del idioma con el que arrancó el motor. Puedes usar la interfaz en español latino con los archivos originales de un mapa en inglés.

Si el mapa no aparece, espera a que termine la descarga y vuelve al selector. Si sigue ausente, comprueba en tu plataforma de juegos que el contenido esté instalado en la misma copia que seleccionaste al instalar NEXO. El instalador de NEXO no incluye los DLC. [Cómo revisar los archivos](validacion-dlc-zombis.md).

[![Luna en el selector de mapas de Zombis](media/v142/moon-picker.png)](media/v142/moon-picker.png)

## Pantalla dividida

Los nombres de las opciones de esta guía corresponden al paquete de español latino. En algunas capturas verás los mismos controles en inglés.

Abre **Pantalla dividida** en Multijugador o en el televisor de Zombis. Cada invitado se une con un mando distinto y elige su perfil. Cambia de perfil con **Tab**, **X** en Xbox o **Cuadrado** en PlayStation. El anfitrión selecciona el mapa y pulsa **Iniciar partida**.

| Multijugador · Cuatro vistas en Stadium | Zombis · Cuatro vistas en Luna |
| :---: | :---: |
| [![Cuatro jugadores locales en Stadium](media/v142/stadium-four.png)](media/v142/stadium-four.png) | [![Cuatro jugadores locales en Luna](media/v142/moon-four.png)](media/v142/moon-four.png) |

## Elegir mando y teclado

Entra a **Ajustes → Controles → Control** para ajustar sensibilidad, vibración y distribución. En **Distribución del control**, presiona un botón del mando que quieras configurar y revisa su puerto. **F3** aplica los iconos del modelo elegido. **F4** vuelve a la detección automática en ese puerto. Puedes explorar la guía sin conectar un mando.

| Mando | Seleccionar | Volver |
| --- | --- | --- |
| Xbox o Steam | A | B |
| PlayStation | Cruz | Círculo |
| Nintendo | B | A |

En el teclado en pantalla, abre **Idioma del teclado** para elegir entre 14 distribuciones. Usa **- _** para los signos del nombre y **ABC** para volver a las letras. Las contraseñas permiten símbolos y caracteres adicionales según el idioma. [Guía de mandos](controllers.md) · [Capturas del menú](gallery.md#controllers).

## LAN Party

Abre **Multijugador → Local → Partida LAN** o elige **Partida LAN** en el televisor de Zombis. El anfitrión pulsa **Crear partida**, elige el mapa y agrega a los jugadores locales. Los invitados usan **Buscar partida** o **Unirse por IP** para una sala oculta. Los puestos locales cuentan dentro del límite de 18 jugadores en Multijugador o cuatro en Zombis.

Si elegiste un alias en el perfil principal, puedes aceptar la sugerencia o escribir otro nombre para la sala. Cuando el anfitrión inicie la partida, selecciona **Unirse a partida**. Si quieren jugar otra, el anfitrión debe mantener la sala abierta. [Guía de LAN](lan-party.md) · [Seguridad y límites de LAN](seguridad-lan.md).

## Online P2P de NEXO

Elige **Jugar** en Multijugador u **En línea** en Zombis. Todos deben tener el mapa y elegir el mismo modo. Las salas de NEXO funcionan sin una cuenta de Plutonium.

1. **Anfitrión** — Entra en **Crear partida → Crear sala**. Puedes esperar solo en la sala. Para agregar una contraseña, usa **Privacidad del grupo**.
2. **Invitación** — Pulsa **F1 → Copiar enlace de sala** y compártelo en privado. El enlace dura un minuto o, si eliges **Hasta el inicio**, caduca al comenzar la partida. Usa **Bloquear sala** cuando todos hayan entrado. Para invitar a alguien más, elige **Abrir con otro enlace**. Los jugadores admitidos siguen en la sala.
3. **Invitados** — Abre **Unirse por enlace**. Antes de pegar el enlace, revisa **Más opciones → Nombre de jugador**. De forma predeterminada se usa el alias que elegiste para el perfil principal, si lo hay. También puedes elegir **NEXO** para recibir un nombre numerado o **Preguntar al entrar** para escribir otro.
4. **Inicio** — Copia el enlace completo, elige **Pegar enlace** y escribe la contraseña si se solicita. Espera a que aparezca la lista de jugadores. El anfitrión puede iniciar con al menos otro jugador humano. Los invitados pulsan **Unirse a partida**.

| Anfitrión | Invitado |
| :---: | :---: |
| [![Crear una sala desde Host Match](media/v141/online-host.png)](media/v141/online-host.png) | [![Entrar por enlace desde Join by Link](media/v141/online-join.png)](media/v141/online-join.png) |

El primer intento dura hasta 30 segundos. Si el anfitrión no responde, el segundo puede durar hasta 90 segundos. Puedes cancelar en cualquier momento. La vigencia de la invitación solo limita las nuevas entradas. La partida depende de la conexión, las reglas elegidas y que el anfitrión permanezca disponible.

### Privacidad y TURN opcional

NEXO usa el puente itty.ws para admitir a los invitados. Con la ruta **Automática**, puede pasar a una conexión directa o usar un retransmisor TURN después de la autenticación. La negociación directa puede revelar tu IP al otro extremo. Para configurar un proveedor de TURN, abre **TURN…** en el instalador.

Para evitar conexiones directas, elige **Ajustes → Jugador → Ruta en línea → Solo ruta privada** antes de crear la sala o pegar el enlace. Basta con que uno de los dos equipos elija esta opción para que su conexión use solo el puente. El servicio ve las direcciones y los metadatos del tráfico. Si falla, la ruta privada se interrumpe. Comparte la contraseña por separado. [Seguridad, privacidad y límites](seguridad-online-s2.md).

## Bots y perfiles

El fondo que elegiste en **Tarjeta de jugador** se conserva en la tarjeta completa. En la [sala](media/v141/bot-lobby.png) verás el rango, la insignia y el emblema. En el marcador el nombre queda sobre la franja del equipo. Si aún no se recibió un rango, ese espacio puede quedar vacío unos instantes.

En Multijugador, el anfitrión abre **Ajustes de bots** en las opciones de la partida. Elige los bots aliados y enemigos o una cantidad única en Todos contra todos. Cero desactiva el grupo. Al comenzar, los jugadores humanos tienen prioridad. En Zombis, los [acompañantes de IA](solo-survivors.md) están disponibles en Solo.

En **Ajustes → Jugador**, elige uno de los ocho perfiles locales. En **Cambios de nombre**, selecciona **Guardar en esta PC** o **Esta sesión** antes de usar **Cambiar nombre**. El nombre temporal dura hasta que cierres el juego. Usa de 3 a 16 caracteres con letras de la A a la Z, números, guiones o guiones bajos. Incluye al menos una letra o un número. Cada perfil conserva sus récords de Multijugador y Zombis aunque cambies su nombre.

En Multijugador puedes ver el rango, los puntos COD y la experiencia. **Desbloquear todo** empieza desactivado. Actívalo antes de entrar a una sala si quieres probar el equipamiento disponible sin aumentar tu rango. Las clases y los récords son individuales en pantalla dividida. El rango y las compras pertenecen al perfil principal de esa PC. Queda pendiente verificar todos los desafíos y recompensas para anfitriones e invitados.

[![Registros de Multijugador y Zombis en el menú Jugador](media/v141/player-es-419.png)](media/v141/player-es-419.png)

La opción **Repeticiones locales** está activada de forma predeterminada en Multijugador. Puedes desactivarla antes de entrar en una sala. La grabación guarda la vista del primer jugador de esa PC en `%LOCALAPPDATA%\BO1 Local\demos`. Para verla, abre la consola desde el menú principal de Multijugador y escribe `demo <nombre>` con el nombre de tu propia grabación sin la extensión `.dm_7`. La grabación puede terminar antes que la partida si queda poco espacio o el archivo alcanza su límite. Zombis no tiene esta opción.

## Reanudar la campaña

Usa **Campaña → Reanudar partida** con la misma cuenta de Windows. El juego recupera la misión y la dificultad con los datos de la sesión actual. Si la pantalla quedaba en negro al reanudar con una versión anterior, respalda `%LOCALAPPDATA%\BO1 Local`, actualiza y vuelve a intentarlo. Conserva tanto `players\campaign.nxs` como `players\campaign.nxs.bak`. El juego puede recurrir a la segunda copia si falla la primera.

Si el problema continúa, busca `emergencia-sp.log` en la carpeta `Registros` de BO1 Local. Anota la misión y el código del error. Oculta nombres, rutas personales y enlaces privados al comunicar el problema.

## Imagen y sonido

En **Ajustes → Gráficos**, selecciona el nivel de SMAA. **Nitidez** ajusta la nitidez en T2x y 4x. Elige **Desenfoque de movimiento** y ajusta **Intensidad** por separado. Pulsa **Aplicar**. [Ver los controles](gallery.md#graphics) · [Audio de Windows y límites por dispositivo](windows-audio.md).

[Guía completa en inglés](play.md) · [Volver al proyecto](../README.md)
