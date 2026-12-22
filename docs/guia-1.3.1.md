[Nexo BO1](../README.md) / Guía en español

# NEXO BO1 1.3.1 · Online P2P, LAN y pantalla dividida

[Instalador de Windows](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/download/v1.3.1/Nexo-BO1-1.3.1.exe) · [Comprobar la descarga](install.md#verify-the-download) · [Galería](gallery.md) · [Pruebas](validation-1.3.1.md)

Cierra el juego y guarda una copia de tus partidas antes de actualizar. El instalador requiere el juego de PC y los mapas que quieras usar. Elige el ejecutable original y revisa el destino. En una biblioteca de Steam, abre `NexoBO1.exe` para jugar con el parche. En otra instalación compatible, usa tu acceso habitual.

## Online P2P de NEXO

Puedes jugar **Multijugador y Zombis por Internet** con una sala privada de NEXO. El anfitrión aloja la partida en su PC y comparte un enlace con el grupo. Esta opción funciona sin cuenta de Plutonium. OpenBLOPS tiene su propia configuración para crear partidas.

| Anfitrión | Invitado |
| --- | --- |
| En **Online → Crear partida**, elige **NEXO → Crear sala**. | Abre **Online** en el mismo modo de juego y usa la misma versión. |
| Si quieres contraseña, configúrala en **Privacidad** antes de invitar. Abre **Enlace de sala** con **F1**, elige **Copiar enlace de sala** y compártelo por privado. | Copia la invitación completa y elige **Unirse por enlace → Pegar enlace**. Entras como NEXO. Solo se te pedirá la contraseña si la sala tiene una. |
| Cuando veas al menos un invitado en la sala, puedes iniciar la partida. | Espera a que aparezca la lista de jugadores. Cuando empiece la partida, elige **Unirse**. |

| Enlace de sala · Anfitrión de Zombis | Unirse por enlace · Invitado de Zombis |
| :---: | :---: |
| [![Enlace oculto y estado de la conexión en F1](media/v130/nexo-p2p-bridge-room.png)](media/v130/nexo-p2p-bridge-room.png) | [![Pegar la invitación del anfitrión sin devolver un enlace](media/v130/nexo-p2p-bridge-join.png)](media/v130/nexo-p2p-bridge-join.png) |

**Una invitación sirve para el grupo** hasta completar 18 jugadores en Multijugador o 4 en Zombis, incluido el anfitrión. Puedes copiarla varias veces. La vigencia puede ser de un minuto o sin límite mientras la sala siga abierta. Si generas otro enlace, el anterior deja de funcionar y quienes ya entraron siguen conectados. Ocúltalo antes de tomar capturas.

**Para elegir otro nombre**, antes de pegar el enlace selecciona **Más opciones → Nombre de jugador → Preguntar al entrar**. El enlace compartido no requiere enviar una respuesta. El pase individual es una modalidad aparte.

### Un solo enlace, incluso si el router bloquea la entrada

Instalen **Nexo-BO1-1.3.1.exe** en todas las PC y creen una sala nueva. Online está disponible para Multijugador y Zombis. La conexión automática viene incluida en la versión pública.

**Puedes seguir jugando cuando vence el enlace.** NEXO no impone un límite de duración ni una cuota diaria a las partidas activas. El reloj del modo de juego y la vigencia de la invitación se configuran por separado. Si alguien llega tarde, puedes generar otro enlace o elegir **Sin límite** mientras la sala esté abierta. Si el anfitrión cierra el juego o la conexión se pierde por completo, la sesión puede terminar.

Deja **Conexión** en **Automática**. Ambas PC intentan conectarse directamente y abren una conexión saliente cifrada con itty.ws. Si la red descarta el primer contacto, NEXO puede usar ese puente para entrar y jugar. Cuando se confirma una ruta directa, el tráfico del juego puede pasar a ella. Cada invitado puede usar una ruta distinta. El anfitrión sigue controlando la partida en su PC.

Si pulsas **Copiar enlace de sala** mientras se prepara, espera el aviso **Copiado** antes de cambiar de ventana. Si cambias de ventana o copias otra cosa antes del aviso, vuelve al juego y pulsa **Copiar**. Con **F1** puedes revisar la vigencia y la conexión.

| Mensaje del anfitrión | Qué significa |
| --- | --- |
| Puente cifrado disponible | Esta PC llegó al servicio. La lista de invitados sigue mostrando solo a quienes completaron el ingreso. |
| Por puente cifrado | El número indica cuántas conexiones verificadas están usando el puente en ese momento. |
| Puente no disponible | El servicio no está respondiendo o rechazó la conexión. Las PC todavía pueden usar una ruta directa si la red lo permite. |
| Solo direcciones privadas | Ambas PC necesitan una red común con ese enlace. |
| Esperando solicitud | Todavía no llegó una solicitud válida. |
| Solicitud recibida o Verificando acceso | Continúan las comprobaciones. Si configuraste una contraseña, el invitado debe ingresarla. |
| Invitados en sala | La lista confirma cuántos invitados entraron. |

**Sin respuesta** significa que el juego no pudo confirmar la conexión. El primer intento dura hasta 30 segundos. Si hace falta, hay un reintento automático de hasta 90 segundos. Puedes cancelar cualquiera de los dos. El reloj del enlace corre por separado. Para una prueba entre redes distintas, elige **Sin límite** antes de compartir y mantén la sala abierta. Si la invitación venció o cambió el puerto, pulsa **Generar otro enlace** y comparte el nuevo. El juego solo confirma el cierre de la sala cuando recibe el aviso del anfitrión.

### Si notas tirones o retrocesos

Revisa **F1** en la sala. El mensaje de puente disponible indica que la PC pudo contactar al servicio. El contador de uso indica cuántos invitados dependen del puente. Permanece en **Automática** para que el juego vuelva a la conexión directa cuando se estabilice. Si el problema persiste, prueben con otro anfitrión y comparen el ping en el mismo mapa. Para reportar un error, incluye el modo, el número de jugadores y el estado de la conexión. Oculta el enlace y las direcciones IP.

### Privacidad y opciones de red

Antes de crear la sala o pegar la invitación puedes cambiar **Más opciones → Conexión**.

- **Automática** abre el puente, incluso si al final juegas por la ruta directa. El anfitrión puede solicitar un puerto UDP temporal a su router. NEXO puede consultar STUN de Cloudflare en ambos equipos para conocer la IP y el puerto externos.
- **Directa + router** permite solicitar el puerto temporal y omite itty.ws y STUN en esta PC.
- **Direcciones locales** solo usa las direcciones de la PC. Omite el puente, STUN y la solicitud al router.

El puerto temporal se solicita por 120 segundos, se renueva durante la sesión y se pide retirarlo al cerrar. NEXO deja intactos el firewall y los controladores de red.

El puente puede ver la IP, un identificador aleatorio de la sala, los horarios y el volumen del tráfico. El juego cifra los mensajes antes de enviarlos. El enlace y la contraseña se quedan fuera del servicio. **Comparte el enlace en privado** porque contiene datos de conexión y permite solicitar acceso. Para mayor protección, usa una contraseña distinta y compártela por separado.

itty.ws es un [servicio comunitario gratuito con límites de uso](https://ittysockets.com/terms). Consulta su [política de privacidad](https://ittysockets.com/privacy). Si ambas redes impiden la conexión directa y alguna bloquea el servicio, no se podrá entrar por esta vía.

[Ver capturas de Online P2P](gallery.md) · [Estados de conexión](play.md#connection-status)

## Compartir una pantalla

1. Conecta los mandos por USB o emparéjalos en Windows antes de asignar lugares. Abre el juego con el mando o el teclado que va a usar J1.
2. En Multijugador o Zombis, entra a **Pantalla dividida**. Cuando aparezca el aviso para añadir un mando, pulsa **A** en Xbox o Steam, **cruz** en PlayStation o **B** en Nintendo. Repite con cada invitado, hasta cuatro jugadores en la misma PC.
3. Confirma que cada mando mueve a un solo jugador. Elige el mapa e inicia la partida. La campaña es para un jugador.

<a id="conectar-las-pcs"></a>

## Conectar las PCs por LAN

El límite de la sala es de **18 jugadores en Multijugador** o **4 en Zombis**. Cada puesto local ocupado en la PC anfitriona cuenta para ese total.

1. Usa la misma versión en todas las PCs. En Multijugador entra por **Local → LAN Party**. En Zombis elige **LAN Party** en el televisor.
2. El anfitrión elige **Crear partida**, conecta los mandos locales y selecciona el mapa. Puede modificar la privacidad, permitir o bloquear incorporaciones durante la partida y definir una contraseña. En Zombis, la cantidad de jugadores que se espera incluye a los locales.
3. Los invitados usan **Buscar partida** o **Unirse por IP**. Para una sala sin listar, pídele al anfitrión la dirección IPv4 local y el puerto de juego. Escribe tu nombre y, si corresponde, la contraseña.
4. La columna de estado indica quién es el anfitrión y qué jugadores están en la partida. Los alias NEXO se numeran dentro de la sala. En MP, antes de pulsar **Unirse**, puedes revisar tus clases, rachas y presentación del rango. En Zombis puedes quedar como espectador hasta que el mapa permita entrar.

[![Regreso al lobby en Multijugador](media/v130/mp-return.png)](gallery-1.3.0.md#lan-party)

Para jugar de nuevo, el anfitrión puede terminar la partida primero y quedarse en el lobby. Espera a que los invitados figuren en la sala antes de iniciar otra partida. Usa **Atrás** desde el lobby para salir del grupo. Si se cierra el juego del anfitrión, será necesario crear otra sala.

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
