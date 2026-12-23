[NEXO BO1](../README.md) / Guía en español

# NEXO BO1 1.3.2 · Pantalla dividida, LAN y Online P2P

**[Descargar para Windows](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.3.2/Nexo-BO1-1.3.2.exe)** · [Verificar la descarga](install.md#verify-the-download) · [Capturas](gallery.md) · [Resultados de las pruebas](validation-1.3.2.md)

Para jugar a **Multijugador** o **Zombis**, instala el parche en tu copia de Call of Duty: Black Ops (2010) para PC. Cada equipo necesita los mapas que vayan a usar. La campaña es para un jugador.

[![NEXO BO1 1.3.2 con capturas del juego en Array, Nuketown y Kino der Toten](media/v132/nexo-1.3.2-gameplay.png)](media/v132/nexo-1.3.2-gameplay.png)

| Opción | Multijugador | Zombis |
| --- | :---: | :---: |
| [Pantalla dividida](#compartir-una-pantalla) en una PC | 2 a 4 | 2 a 4 |
| [LAN Party](#conectar-las-pcs) en la misma red | Hasta 18 | Hasta 4 |
| [Online P2P](#online-p2p-de-nexo) por Internet | Hasta 18 | Hasta 4 |

## Instalar o actualizar

1. Cierra el juego y respalda tus partidas. El instalador se distribuye sin firma digital. Comprueba su SHA-256 antes de ejecutarlo.
2. Abre el instalador, selecciona el ejecutable original de Black Ops, revisa la carpeta y pulsa **Instalar Nexo**. Puedes omitir **TURN…**. Cada PC debe usar la misma versión.
3. En Steam, abre `NexoBO1.exe` desde la carpeta del juego. Steam conserva el acceso al original. En otras instalaciones compatibles, usa tu acceso habitual.

[![Instalador de NEXO BO1 1.3.2 en español](media/v132/es.png)](media/v132/es.png)

Si necesitas volver a la instalación anterior, cierra el juego y usa **Restaurar** en el instalador cuando esté disponible. [Ayuda para instalaciones de Steam](install.md#steam-libraries)

## Compartir una pantalla

Conecta los mandos y entra a **Multijugador → Pantalla dividida** o **Zombis → Pantalla dividida**. Cada invitado usa un mando distinto y elige su perfil. Pulsa **A** en Xbox o Steam, **cruz** en PlayStation o **B** en Nintendo. El anfitrión elige un mapa e inicia la partida.

[![Cuatro jugadores en Nuketown. Solo el cuarto está apuntando con la mira.](media/v129/aim-four.webp)](media/v129/aim-four.webp)

Cada jugador tiene su propia cámara e interfaz. También puedes [asignar pantallas y salidas de audio](play.md#player-display-and-audio) o [pausar en grupo](play.md#pause-and-return). En solitario puedes jugar con [bots en Multijugador](play.md#play-against-bots-in-multiplayer) o [supervivientes controlados por la IA en Zombis](solo-survivors.md).

<a id="conectar-las-pcs"></a>

## Conectar varias PC por LAN

En Multijugador, selecciona **Local → LAN Party**. En Zombis, elige **LAN Party** en el televisor. El anfitrión usa **Crear partida**, conecta los mandos locales y selecciona el mapa. Cada jugador local ocupa un lugar en la sala. Los invitados usan **Buscar partida** o **Unirse por IP**.

[![Dos jugadores de vuelta en la sala LAN de Nuketown](media/v130/mp-return.png)](media/v130/mp-return.png)

Para jugar otra partida juntos, el anfitrión puede terminar la partida y quedarse en la sala. Espera a que todos aparezcan en la lista antes de iniciar otra. Cerrar el juego del anfitrión termina la sesión. [Ayuda de LAN](lan-party.md) · [Seguridad en la red local](seguridad-lan.md)

## Online P2P de NEXO

El anfitrión aloja la partida en su PC y comparte un solo enlace. Para las salas privadas de NEXO puedes jugar sin cuenta de Plutonium. Todos deben entrar al mismo modo y dejar **Conexión** en **Automática**.

1. **Anfitrión** — Entra en **Online → Crear partida → NEXO → Crear sala**. Configura la contraseña en **Privacidad** si quieres una capa adicional de protección. Pulsa **F1 → Copiar enlace de sala** y envíalo por privado.
2. **Invitados** — Copien la invitación completa. En el juego, elijan **Online → Unirse por enlace → Pegar enlace**. Escriban la contraseña si se solicita.
3. **En la sala** — Cuando aparezca el primer invitado confirmado, el anfitrión puede iniciar la partida. Los invitados eligen **Unirse**.

| Sala de Zombis | Entrada del invitado |
| :---: | :---: |
| [![Anfitrión e invitado en Kino der Toten](media/v130/nexo-p2p-zm-lobby.png)](media/v130/nexo-p2p-zm-lobby.png) | [![Pegar la invitación una sola vez](media/v130/nexo-p2p-bridge-join.png)](media/v130/nexo-p2p-bridge-join.png) |

El enlace dura un minuto de forma predeterminada. Antes de que venza, puedes elegir **Sin límite** mientras la sala esté abierta o generar un enlace nuevo. Los jugadores que ya entraron pueden seguir jugando. NEXO no limita la duración de la sesión. Las reglas del modo siguen vigentes.

### Cómo revisar la conexión

Con 1.3.2 en ambos extremos, NEXO compara la latencia, sus variaciones y la pérdida de paquetes de cada conexión. Puede cambiar de ruta sin volver a crear la sala. Abre **F1** en la sala del anfitrión para ver cuántas conexiones usan cada ruta.

| Estado | Significado |
| --- | --- |
| P2P | Conexión directa entre el invitado y el anfitrión. |
| TURN | Tráfico a través de un retransmisor UDP configurado por uno de los dos. |
| itty.ws | El puente de respaldo transporta los datos cifrados. |
| Comprobando ruta | Falta una respuesta reciente para confirmar la conexión. |

Si nadie responde, el primer intento dura hasta 30 segundos y el segundo hasta 90 más. Puedes cancelar ambos. Revisa el modo, la vigencia del enlace y que el anfitrión siga en la sala. Si notas tirones, anota la ruta, el modo, el número de jugadores y el ping antes y después del cambio. Oculta las direcciones, enlaces y credenciales en las capturas.

### Privacidad y TURN opcional

El primer contacto necesita una conexión directa o acceso a itty.ws. Una vez verificado el invitado, TURN puede aportar otra ruta. Si todas fallan, la conexión puede interrumpirse. Un cambio de ruta también puede producir una pausa breve.

En **Automática**, NEXO contacta con itty.ws, puede consultar STUN de Cloudflare y solicitar un puerto temporal al router del anfitrión. Las opciones **Directa + router** y **Direcciones locales** omiten los servicios externos. El tráfico de la sala y la partida se cifra entre cada invitado y el anfitrión. Los servicios de red pueden ver direcciones y metadatos. [Límites de itty.ws](https://ittysockets.com/terms)

Si tienes acceso autorizado a un servicio TURN gratuito, abre **TURN…** en el instalador. Ingresa el servidor, puerto UDP, usuario y contraseña TURN. Guarda los cambios y vuelve a crear la sala. **Quitar acceso** borra la credencial de NEXO de tu cuenta de Windows. El instalador no incluye cuentas ni suscripciones. Los proveedores pueden imponer cuotas y vencimientos. [Configuración opcional para el anfitrión](turn.md)

[![Configuración de TURN en español con los campos vacíos](media/v132/es-turn.png)](media/v132/es-turn.png)

## Elegir mando y teclado

[Comparar mandos y botones](gallery-1.3.0.md#controllers) · [Guía técnica de mandos en inglés](controllers.md)

En **Ajustes**, abre **Distribución del mando** con F1. Usa Tab para cambiar de marca y las flechas para ver los modelos. Dentro de la guía, F2 muestra botones adicionales donde estén disponibles, F3 elige los iconos del puerto, F4 recupera la detección automática y F5 alterna el apuntado por movimiento en dispositivos compatibles. Mantén el gatillo izquierdo para usarlo. Los sensores y botones traseros dependen del mando y del controlador de Windows.

En la guía, **PAD** indica el puerto. **AUTO** usa la detección de SDL, **PREVIEW** te deja recorrer imágenes y **MANUAL** indica que guardaste una selección con F3. Elegir iconos no cambia la posición de los botones. En **Ajustes → Mando** puedes cambiar la distribución de botones y palancas.

Si dos jugadores se mueven con el mismo mando, revisa si Windows recibe tanto el dispositivo físico como uno virtual. Usa una sola ruta de entrada. Si desaparece un mando, reconéctalo antes de continuar. Vuelve a la sala para reasignarlo si Windows cambió su identidad. Cuando un adaptador oculta el modelo, elige los iconos con F3.

En Nintendo, B confirma y A vuelve. Los Joy-Con se usan en pareja. El Wii U GamePad necesita un adaptador compatible. Si el controlador se anuncia como Xbox, puedes seleccionar otros iconos manualmente.

En el teclado, alterna letras, símbolos, mayúsculas y acentos según el campo. El botón **Mostrar** permite revisar la contraseña y volver a ocultarla. Las salas sin listar pueden seguir recibiendo conexiones por IP. Para restringir el acceso, elige una contraseña exclusiva. [Cómo se protege el tráfico LAN](seguridad-lan.md).

## Conservar las estadísticas

Selecciona siempre el mismo perfil local. Se guardan por separado las sesiones, mejor puntuación, bajas, asistencias y muertes que informa cada modo. El jugador individual de una PC invitada usa su perfil principal. Los números de invitado de la sala no identifican partidas anteriores.

Nexo alterna dos generaciones de archivos protegidos con la cuenta de Windows. Conserva la carpeta `BO1 Local` y el perfil de Windows. Copiar los archivos a otra PC o cuenta puede impedir su lectura. El juego preserva los archivos anteriores. Si las dos copias protegidas están dañadas, evita sobrescribirlas. Un cierre brusco puede perder los últimos cambios.
