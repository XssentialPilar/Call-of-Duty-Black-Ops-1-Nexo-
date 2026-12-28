# NEXO BO1 1.3.12 · Notas de versión para Windows

## Antes de actualizar

1. Cierra el juego. Conserva una copia de `%LOCALAPPDATA%\BO1 Local` en la misma cuenta de Windows. Los datos protegidos pueden requerir esa cuenta y ese equipo.
2. Comprueba el SHA-256 del instalador con `Get-FileHash .\Nexo-BO1-1.3.12.exe` y compáralo con `SHA256SUMS.txt` obtenido por un canal de confianza. Selecciona el ejecutable de tu copia de BO1 en el selector de Windows. La cabecera usa una captura del juego.
3. Para LAN u Online, instala esta misma compilación en cada PC. Crea una sala nueva y comparte una invitación nueva en privado. Los enlaces de versiones anteriores no sirven. El anfitrión y los invitados deben coincidir en modo y mapa.

También puedes usar el ZIP manual si ya tienes las dependencias de Windows del juego. Verifica su SHA-256, extráelo en una carpeta vacía y copia únicamente `NEXO-BO1.exe` y `NexoBO1` junto a tu `BlackOps.exe` original. Inicia `NEXO-BO1.exe`. No mezcles los dos métodos ni carpetas de versiones diferentes. Consulta la [guía de instalación](install.md) antes de actualizar. Los paquetes no llevan firma de editor Authenticode. Las sumas sirven para comprobar la integridad de la descarga.

## Qué cambió

**Playercard.** Corregimos el cálculo de transparencia del contorno de los emblemas. Los huecos dejan ver el fondo elegido y los colores del diseño se conservan. La prueba incluyó editar, guardar, volver a abrir y revisar la miniatura. Los listados muestran el rango y la insignia de cada jugador sin el fondo personalizado. El lobby conserva el emblema sobre transparencia y el marcador deja el nombre sobre la franja del equipo. Si falta el rango, el juego espera los datos de esa fila sin asignarle el prestigio de otro perfil.

**Bots de Multijugador.** El anfitrión abre **Edit Game Options → Bot Settings** en la sala LAN u Online. Usa las flechas del teclado o la cruceta. Con mouse, haz clic en las flechas del valor o usa la rueda sobre la fila. Con mando, A aumenta y la izquierda reduce. Cierra y vuelve a abrir para comprobar cantidad y dificultad. En modos por equipos se configuran aliados y enemigos por separado. En todos contra todos hay una sola cantidad. El valor cero desactiva el grupo.

Ahora las entradas llegan a la fila editable. Abrir una sala o cambiar su ocupación ya no borra la preferencia. Al iniciar, los humanos tienen prioridad dentro del límite de 18 plazas y de cada equipo. Online requiere otro jugador humano. Los ajustes de LAN y Online se mantienen separados de entrenamiento y de las partidas locales de pantalla dividida.

**Progreso.** En **Campaign → Resume Game** se carga el último punto válido. Se comprueban el archivo `players\campaign.nxs` y su respaldo `campaign.nxs.bak`. El guardado de campaña corresponde a la cuenta de Windows. El parche no recupera puntos que nunca se escribieron en disco. En **Settings → Player**, el registro de MP y Zombis conserva partidas, mejor puntuación, bajas, asistencias y muertes de cada perfil local, incluso si juega una sola persona en esa PC. Las estadísticas no permiten retomar una sesión de red cerrada.

**Repeticiones de MP.** En **Settings → Player → Local Replays** puedes desactivar la grabación automática antes de entrar a la sala. Cada PC guarda la perspectiva de su primer jugador en `%LOCALAPPDATA%\BO1 Local\demos`. El indicador REC sustituye al nombre de archivo en pantalla. Para reproducir, abre la consola en el menú principal de MP y escribe `demo` seguido de un espacio y del nombre del archivo sin la extensión `.dm_7`. Usa solo tus propias grabaciones. Pueden contener nombres y eventos de partida. No incluyen otras cámaras libres, captura de video ni subida a File Share. No hay grabación de Zombis.

El grabador comprueba que quede más de 1 GiB libre y revisa periódicamente el umbral de 256 MiB por archivo. La grabación puede terminar antes que la partida. Los archivos anteriores se conservan. Si tienes poco espacio, desactiva la opción. La reproducción local evita las operaciones de conexión al servidor y no suma estadísticas.

## Red y límites

- Esta edición exige el protocolo de 1.3.12 en descubrimiento, invitación y admisión. El enlace usa una clave aleatoria nueva y cifrado autenticado AES-256-GCM. Se comprueban versión, modo e intención del enlace. El tráfico de cada invitado se protege hasta el anfitrión mediante DTLS 1.2. Usa una contraseña independiente para limitar quién entra si alguien reenvía tu enlace.
- Los mensajes inválidos se descartan. Los presupuestos de tráfico y las colas limitan el trabajo que puede generar un remitente. No hay represalias ni bloqueos permanentes por equivocarse al pegar. La versión sirve para separar protocolos y no certifica el binario del otro jugador. Tampoco puede impedir que alguien pegue texto en un cliente antiguo.
- Para evitar que los participantes se conecten directamente entre sí, elige **Settings → Player → Online Route → Bridge Only** en ambas PC antes de crear la sala. Genera otro enlace. El puente externo itty.ws ve las direcciones y metadatos del tráfico. En este modo, si el puente falla, la conexión no pasa a directa. En Automático o LAN, la dirección de red puede ser visible al otro extremo. No se usa la MAC como identidad del jugador.
- La aplicación no puede evitar la saturación del acceso a Internet. El ensayo local no mide el ping entre casas ni garantiza disponibilidad del puente.

## Verificación

| Caso | Resultado observado |
| --- | --- |
| Playercard | Diseño con letra azul de contorno y ancla roja sobre el fondo elegido. Se verificaron ocho perfiles de prueba y dos tarjetas distintas en red. La prueba de transporte distinguió rangos de jugadores con el mismo nombre y comprobó la reasignación de filas al salir un participante. |
| LAN en Nuketown | Cuatro plazas locales y un invitado. Tres bots enemigos en Hardened. El selector mantuvo sus valores al reabrirlo. |
| Todos contra todos en LAN | Cinco jugadores humanos y cuatro bots en Hardened. Se ajustó el contador único con teclado, entradas de mando y las dos flechas con el mouse. |
| Online en Radiation | Dos procesos en la misma PC. Invitación aceptada, tres bots Hardened, ambas flechas del mouse y entradas simuladas de mando. La validación de la conexión terminó en 1,297 ms. El rango y el emblema del invitado estuvieron disponibles 641 ms después de detectar su presencia. Ambos procesos cerraron con código 0. |
| Red | Prueba de transporte de un anfitrión y 17 invitados locales, 48 ecos por invitado. Se probaron rechazo de versiones incompatibles, invitaciones alteradas, límites de cola y reconexión. |
| Campaña | Cuba. Un segundo proceso recuperó el mismo instante de juego, la misma posición y 100 de vida. |
| Repetición local | Se grabó la vista principal de Nuketown, se abrió de nuevo en otro proceso, avanzó hasta el final y regresó al menú de MP. Salida con código 0. |
| Cámaras y SMAA | En 1920 × 1200, cuatro vistas de MP y tres de Zombis. Se verificaron 28 combinaciones de vista y calidad de SMAA, el historial temporal, giros por separado, imagen quieta y activación del desenfoque. |
| Instalador | Se validaron los 96 recursos empaquetados, la integridad de los nueve binarios vinculados al lanzador y la coincidencia de los 47 archivos de juego con el ZIP. Se probaron 14 idiomas, 24 casos de instalación incompleta y seis pruebas aisladas de recuperación de audio. |

### Estabilidad de MP

El volcado del fallo de física en la transición de Nuketown a Radiation mostró una coordenada extrema en un volumen de colisión. Al elevarla al cuadrado se desbordaba el cálculo de la normal. El motor comprueba los límites antes de usar los vértices, descarta resultados degenerados y limpia estados de colisión al cambiar de mapa. La rotación de prueba con cuatro jugadores locales terminó sin repetir la aserción. No se identificó qué escribió originalmente ese valor en el vértice.

El desenfoque se integra en el motor antes del HUD. Los ensayos de cámara no registraron vectores inválidos ni cambios de alfa. Las mallas animadas dieron señal en las cuatro cámaras de duelo por equipos y las tres de Zombis. En duelo por equipos, los objetos rígidos mostraron cambios medibles en dos de las cuatro vistas. En Todos contra todos los registramos en las cuatro vistas y en Zombis en las tres. Estas observaciones corresponden a escenas distintas. La prueba no cubre todos los mapas, equipos físicos ni combinaciones de efectos.
