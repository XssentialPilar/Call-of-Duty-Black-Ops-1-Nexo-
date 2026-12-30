# Seguridad de LAN Party en NEXO BO1 1.4.2

## Antes de jugar

Instala **NEXO BO1 1.4.2 en todas las PC**. Todos deben elegir el mismo modo, Multijugador (MP) o Zombis (ZM), y tener el mapa de la partida. El buscador descarta los anuncios de otras versiones. **Unirse por IP** omite la búsqueda y mantiene los mismos controles de versión, modo y acceso. Si el anfitrión no responde, comprueba primero estos datos y que ambos equipos estén en la misma subred.

El [directorio LAN](../engine/overlay/src/client/bo1_lan.cpp) usa IPv4 local. Ethernet y Wi-Fi pueden compartir subred. El aislamiento de clientes en una red de invitados puede impedir la comunicación incluso por IP. Mantén activo el firewall y revisa el permiso del juego para la red privada.

| Opción | Efecto |
| --- | --- |
| Sala anunciada | El anfitrión envía una etiqueta, versión, mapa, modo, ocupación y puerto de juego en claro al grupo multicast `239.255.42.53`, puerto UDP `47743`. |
| Sala sin listar | El anfitrión omite el anuncio. Un equipo de la subred que conozca la dirección y el puerto aún puede solicitar acceso. |
| Sin contraseña | Cada invitado establece su propio canal cifrado con el anfitrión. Los datos iniciales son públicos. La sala abierta carece de una prueba de identidad del anfitrión o del invitado. |
| Con contraseña | Las partes deben demostrar que conocen el secreto compartido. Quien lo conoce puede tomar un alias o crear otra sala. Usa una contraseña larga y exclusiva y compártela por un canal de confianza. |
| Incorporación en curso desactivada | Al comenzar la partida se detienen los anuncios. Una consulta de ingreso recibe el estado `Closed` sin la lista de jugadores. El servidor decide la admisión final. |

La etiqueta `KEY 12AB34CD` indica una sala con contraseña y `LAN 12AB34CD` una sala abierta. Los ocho dígitos corresponden a los primeros cuatro bytes de la sal de la sala. Al [seleccionar una fila](../engine/overlay/src/ui/bo1_lan_party.inl), el cliente compara esa etiqueta con la oferta recibida. Esto ayuda a detectar que otra sala reutilizó la dirección. La etiqueta es pública y solo sirve como referencia. Al ingresar la IP a mano se omite esa comparación. Si esperabas que se solicitara una contraseña y el juego permite entrar sin ella, cancela y confirma la sala con el anfitrión.

Los alias, las tarjetas de jugador de MP y las partidas viajan dentro del canal establecido entre cada invitado y el anfitrión. El anfitrión procesa los datos de juego. La red aún puede observar direcciones, puertos, tamaños y tiempos de envío. El cifrado del canal tampoco protege una PC comprometida ni evita que se sature la conexión física.

## Cómo se verifica la versión

La [versión de red](../engine/overlay/src/client/bo1_network_version.h) de esta edición es `0x01040200`. El número de protocolo del motor, `1044`, es común a varias versiones y por sí solo resulta insuficiente. El cliente y el anfitrión exigen una coincidencia exacta en estas etapas. Las posiciones cuentan desde cero y los enteros de red se envían con el byte más significativo primero.

| Etapa | Formato de 1.4.2 | Control de versión |
| --- | --- | --- |
| Descubrimiento | `NXL1`, 89 bytes, formato 4 en el byte 4 | Bytes 85–88 |
| Saludo por el puerto UDP del juego | `T5P1NXD4`, 120 bytes, mensajes `Query`, `Offer` y `Confirm` | Bytes 52–55. En LAN los bytes 56–83 van en cero. |
| Intercambio de claves | `T5P1NXJ4`, dos rondas y cuatro mensajes | La derivación incluye la versión del saludo y el contexto de 1.4.2. |
| Sala y controles de MP | `T5P1NXLR`, 509 bytes antes del cifrado, formato 3 en el byte 8 | Bytes 505–508. Cada lista de jugadores también incluye un anuncio con su propia versión. |

La edición 1.4.2 separa el descubrimiento LAN y también los pases locales de acceso. En Online el puente deriva el identificador de la ruta de la versión, el modo y la sala. Las rutas de MP y Zombis usan prefijos distintos, `nx4m` y `nx4z`, y se comprueba el formato `NX4`. No hay negociación para volver a la versión de red anterior.

El formato y la longitud de una trama pueden coincidir con los de una edición anterior. También se verifica el identificador de la versión. Un saludo incompatible se descarta sin habilitar el canal de juego. La comprobación de versión separa protocolos incompatibles. No comprueba la integridad del ejecutable remoto.

## Canal entre el invitado y el anfitrión

1. **Saludo.** El [transporte](../engine/overlay/src/client/bo1_secure.cpp) comprueba el modo, la versión y el destino. El invitado genera un valor aleatorio de 16 bytes. La oferta incluye la sal pública de la sala, también de 16 bytes. El anfitrión exige la devolución de una cookie HMAC-SHA256 vinculada a la oferta, la IP y el puerto de origen antes de reservar una negociación. Su validez es de 30 segundos.
2. **Entrada de la negociación.** En una sala abierta se forma con `Nexo BO1 Open 2`, el terminador y la sal. Con contraseña, Windows CNG ejecuta PBKDF2-HMAC-SHA256 con 600 000 iteraciones y la sal de la sala para obtener 32 bytes. El transporte admite hasta 1 MiB de entrada sin contar el terminador. La contraseña y su derivación local quedan fuera del saludo. Al cerrar el editor antes de crear una sala, [Windows protege la copia temporal en memoria](https://learn.microsoft.com/en-us/windows/win32/api/dpapi/nf-dpapi-cryptprotectmemory) para este proceso. El juego necesita el texto al editarlo y durante la derivación. Quien controle el proceso todavía puede acceder a él.
3. **Clave por conexión.** [J-PAKE sobre P-256 con SHA-256](../engine/overlay/src/client/bo1_pake.h) produce un secreto compartido. HKDF-SHA384 deriva una PSK temporal de 256 bits. Usa como sal los primeros 84 bytes de `Confirm`, que incluyen la versión y excluyen el tiempo de emisión y la cookie. El campo `info` vale `NEXO-BO1/1.4.2/DTLS1.2/PSK-AES256-GCM-SHA384`. La identidad PSK es `NEXO-BO1/1.4.2/DTLS`. Ambas cadenas identifican el protocolo y son públicas.
4. **Confirmación.** El [adaptador DTLS](../engine/overlay/src/client/bo1_dtls.cpp) acepta únicamente [DTLS 1.2](https://www.rfc-editor.org/rfc/rfc6347.html) con [`TLS_PSK_WITH_AES_256_GCM_SHA384`, código `0x00A9` o 169](https://www.rfc-editor.org/rfc/rfc5487.html#section-2). Mbed TLS procesa su cookie y los mensajes `Finished`. El adaptador comprueba el perfil negociado antes de admitir datos de sala o partida. Activa la protección contra repeticiones y desactiva la renegociación y los tickets de sesión. Si falla la negociación, se cancela el acceso sin pasar a juego en claro.

La compilación Win32 integra Mbed TLS 4.1.2 y TF-PSA-Crypto 1.1.2. El [preparador del SDK](../tools/prepare_dtls.py) verifica el archivo de distribución. El adaptador comprueba ambas versiones al compilar y al inicializar las bibliotecas.

## Estructura de la sala

El [protocolo de sala](../engine/overlay/src/client/bo1_lan_protocol.h) usa la misma longitud para consultas y respuestas. En una consulta LAN, el cliente incluye un identificador de solicitud, la IPv4 y el puerto de destino. El invitado solo acepta la respuesta del extremo esperado con el identificador vigente. Las respuestas `Lobby`, `Waiting` y `Playing` tienen esta estructura.

| Bytes | Contenido |
| --- | --- |
| 0–19 | Prefijo, formato, cupo del modo, tipo, byte reservado, identificador de solicitud e identificador de sesión |
| 20–108 | Anuncio de 89 bytes con la etiqueta, la ocupación y el mapa |
| 109–504 | 18 espacios de 22 bytes. Cada uno contiene un alias de hasta 20 caracteres con terminador y un byte de nivel y carga. Los espacios sin usar quedan en cero. |
| 505–508 | Versión exacta de NEXO |

**ZM admite 4 jugadores y MP hasta 18**, incluidos los puestos locales. El bit 7 del nivel indica que el jugador está cargando. Los niveles de MP van de 1 a 50. El valor 0 indica que falta el dato y se usa en ZM. En MP, el [servidor](../engine/overlay/src/client/bo1_lan_engine.inl) incluye únicamente bots que ya están activos. Las [tarjetas de jugador](../engine/overlay/src/client/bo1_lan_cards_protocol.h) usan mensajes separados con el mismo control de versión.

## Límites de LAN

| Operación | Límite o intervalo |
| --- | --- |
| Búsqueda | Hasta 32 filas. El anfitrión anuncia cada 500 ms cuando la sala es visible y admite ingresos. |
| Oferta inicial | Hasta 6 s. Mientras el invitado escribe la contraseña se renueva la oferta cada 10 s. La derivación tiene un plazo separado de 30 s. |
| Negociación | J-PAKE y DTLS comparten 15 s. Se admiten hasta 6 negociaciones pendientes y hasta 3 de una misma IP. |
| Consulta inicial de sala | 1,6 s. Hasta cuatro envíos, aproximadamente a los 0, 150, 550 y 1 150 ms, según los ciclos del juego. |
| Lista de jugadores | Se actualiza cada segundo y pierde vigencia tras 5,5 s. |
| Canal establecido | El transporte libera la conexión tras más de 120 s de inactividad. Una partida con tráfico válido puede continuar más allá de ese intervalo. |

Los [controles de entrada](../engine/overlay/src/client/bo1_ingress.h) separan las consultas iniciales de las confirmaciones. El presupuesto sostenido del anfitrión es de 40 consultas y 24 confirmaciones por segundo. Por IP se reponen 10 y 8 por segundo, respectivamente. Cada canal establecido tiene un presupuesto de recepción de 1 200 datagramas y 4 MiB por segundo, con margen para ráfagas. Son límites de procesamiento local. No garantizan ancho de banda, latencia ni disponibilidad de la red.

El adaptador fija una MTU de 1 472 bytes durante la negociación DTLS. Después comprueba un máximo de 16 384 bytes de aplicación por registro en ambos sentidos. DTLS suma 37 bytes. El máximo de 16 421 bytes de carga UDP puede requerir fragmentación IP. Una trama de sala de 509 bytes ocupa 546 bytes de carga UDP en la red local.

## Cómo comprobarlo

- [Comparación con 1.3.12](../tools/qa/validate_release_isolation.py) en ambos sentidos con controles de la misma versión en los dos modos.
- [Pruebas de versión](../tools/tests/lan_version.cpp) para anuncios, consultas por IP, respuestas de sala, controles y tarjetas en MP y ZM según corresponda.
- [Pruebas de sala y retorno](../tools/tests/lan.cpp) y [pruebas de tiempos](../tools/tests/lan_timing.cpp) para ocupación, acceso, caducidad y reintentos.
- [Prueba Win32 del transporte](../tools/qa/validate_secure_lan.py) y [guía de compilación](build.md#compile-the-modules) para comprobar el canal entre procesos locales. Para evaluar la red física, repite la partida en dos PC distintas.

[Pruebas y límites de la versión 1.4.2](validacion-1.4.2.md)
