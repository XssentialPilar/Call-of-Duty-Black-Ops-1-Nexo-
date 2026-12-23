# Seguridad de LAN Party en NEXO BO1

## Qué cambia para jugar

Usa **la misma versión en todos los equipos**. En ZM y MP, tanto la lista de partidas como la conexión por IP conducen al mismo intercambio por el puerto UDP del juego. El invitado y el anfitrión establecen una clave para esa conexión. Solo después de verificar los mensajes `Finished` de DTLS se habilitan la consulta de ocupantes, las respuestas de sala y los datos de la partida. Si la negociación falla, Nexo cancela la conexión.

**Compatibilidad con 1.2.4.** El [anuncio de descubrimiento](../engine/overlay/src/client/bo1_lan_protocol.h) conserva el prefijo `NXL1`, pero el byte de versión en la posición 4, contando desde cero, ahora vale `2`. El buscador de 1.2.5 descarta los anuncios de 1.2.4. La versión 1.2.4 usaba el saludo anterior y la suite DHE-PSK `0x00AA`. La 1.2.5 exige el saludo `NXD2`, el intercambio `NXJ2` y la suite PSK `0x00A8` con una clave nueva por conexión. Los dos perfiles son incompatibles. Escribir la IP evita depender del anuncio multicast, pero sigue exigiendo el mismo protocolo.

| Configuración | Qué implica |
| --- | --- |
| Sala anunciada | El anuncio multicast en `239.255.42.51`, puerto UDP `47741`, publica una etiqueta de sala, mapa, modo, ocupación y puerto de juego. Esos datos viajan en claro. Los alias de los jugadores se comunican dentro del canal cifrado. |
| Sala sin listar | El anfitrión omite el anuncio. Otro equipo de la red que conozca la IP y el puerto puede solicitar una conexión. |
| Sala abierta | El anfitrión comunica una sal aleatoria de 16 bytes en el saludo. La entrada de J-PAKE se construye con datos públicos y cada conexión deriva su propia clave para cifrar el tráfico. Esta modalidad carece de autenticación de identidad y un intermediario activo podría hacerse pasar por un extremo. |
| Sala con contraseña | Ambos extremos calculan localmente la entrada del intercambio. La contraseña y la clave derivada quedan fuera del saludo. La confirmación de clave acredita el conocimiento del secreto compartido. Quien lo conoce puede elegir su propio alias y también abrir una sala. |
| Incorporación en curso deshabilitada | Una vez iniciada la partida, el servidor indica el cierre y omite la lista de ocupantes. El servidor decide la admisión final. |

En la lista, `KEY 12AB34CD` indica una sala con contraseña y `LAN 12AB34CD` una abierta. Los ocho dígitos hexadecimales corresponden a los primeros cuatro bytes de la sal. Al [elegir una fila](../engine/overlay/src/ui/bo1_lan_party.inl), el invitado conserva la etiqueta y la compara con la que reconstruye a partir de la oferta recibida. Descarta la oferta si difieren. Esto ayuda a evitar confundir salas que comparten dirección en momentos distintos. La etiqueta es pública y carece de valor como prueba de identidad. Al escribir la IP manualmente, el invitado desconoce la etiqueta previa.

Para limitar el acceso, elige una contraseña larga y exclusiva para la sala y compártela por un canal de confianza. Si esperabas una sala con contraseña y el juego propone entrar directamente, cancela y comprueba con el anfitrión que elegiste la sala correcta. El anuncio y la indicación inicial de contraseña todavía carecen de autenticación. El protocolo prescinde de certificados personales. Las direcciones IP, puertos, tamaños de los datagramas y tiempos de transmisión siguen siendo observables.

El [directorio LAN](../engine/overlay/src/client/bo1_lan.cpp) usa IPv4 en la subred local. Ethernet y Wi-Fi pueden compartir esa subred. El aislamiento entre clientes del punto de acceso puede impedir incluso el acceso por IP. El equipo y el punto de acceso eligen la banda inalámbrica. Validar el rendimiento en 2,4, 5 y 6 GHz requiere pruebas físicas por banda.

## Bibliotecas y elección del protocolo

La compilación Win32 usa [Mbed TLS 4.1.2](https://github.com/Mbed-TLS/mbedtls/releases/tag/mbedtls-4.1.2) y [TF-PSA-Crypto 1.1.2](https://github.com/Mbed-TLS/TF-PSA-Crypto/releases/tag/tf-psa-crypto-1.1.2). El [preparador del SDK](../tools/prepare_dtls.py) verifica el SHA-256 del archivo oficial `mbedtls-4.1.2.tar.bz2` y su fichero de sumas. El paquete incluye TF-PSA-Crypto. El [adaptador](../engine/overlay/src/client/bo1_dtls.cpp) comprueba las versiones al compilar y al iniciar la biblioteca.

La elección permite mantener UDP, AES-128-GCM y el mismo flujo de acceso para salas abiertas y con contraseña, sin guardar credenciales individuales. Estas alternativas explican la separación entre el intercambio de claves y el cifrado de los datagramas.

| Opción considerada | Consecuencia para esta versión |
| --- | --- |
| Conservar DHE-PSK de 1.2.4 | [Mbed TLS 4 retiró ese intercambio de DTLS 1.2](https://github.com/Mbed-TLS/mbedtls/blob/mbedtls-4.1.2/docs/4.0-migration-guide.md). La rama [3.6 tiene soporte hasta el 28 de marzo de 2027](https://github.com/Mbed-TLS/mbedtls/releases/tag/mbedtls-3.6.8). |
| ECDHE-PSK con AES-128-GCM | [RFC 8442](https://www.rfc-editor.org/rfc/rfc8442.html) define `0xD001`. La [lista de suites de 4.1.2](https://github.com/Mbed-TLS/mbedtls/blob/mbedtls-4.1.2/include/mbedtls/ssl_ciphersuites.h) omite esa combinación. ECDHE-PSK con ChaCha20-Poly1305 exigiría cambiar el cifrado. |
| Reutilizar el valor de sala directamente como PSK | En una sala abierta ese valor es público. En una protegida sería común a todos los invitados. Usarlo directamente dejaría el canal sin el intercambio efímero de cada par. |
| J-PAKE seguido de DTLS-PSK | El protocolo introducido en 1.2.5 realiza dos rondas previas por conexión y deriva una PSK temporal. DTLS conserva el formato de registros AES-GCM. El intercambio tiene un coste inicial de mensajes y trabajo de CPU. |

La suite `0x00A8` por sí sola carece de intercambio efímero. Lo aporta la fase J-PAKE previa. El encuadre UDP y la unión de ambas fases pertenecen a Nexo. Los RFC y las bibliotecas documentan sus componentes. Las pruebas de este proyecto verifican el funcionamiento y la interoperabilidad de los dos extremos de Nexo.

## Cómo se establece la conexión

1. **Saludo v2.** El [transporte](../engine/overlay/src/client/bo1_secure.cpp) envía `Query`, `Offer` y `Confirm` con prefijo `T5P1NXD2`. Cada mensaje ocupa 120 bytes. Incluye el modo, el destino y un valor aleatorio de 16 bytes generado por el invitado. La oferta y la confirmación incluyen la sal pública de la sala en los bytes 36 a 51. Los bytes 52 a 83 quedan reservados y siempre valen cero. El anfitrión verifica una cookie HMAC-SHA256 ligada a la oferta y al origen antes de reservar la conexión. La cookie caduca a los 30 segundos. Mientras el jugador escribe la contraseña, el cliente solicita una oferta renovada cada 10 segundos.
2. **Entrada de J-PAKE.** En sala abierta, cada extremo forma localmente una entrada de 32 bytes con el texto `Nexo BO1 Open 2`, su terminador y la sal pública de la sala. Con contraseña, [Windows CNG](https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcryptderivekeypbkdf2) ejecuta PBKDF2-HMAC-SHA256 con 600.000 iteraciones y una sal de sala aleatoria de 16 bytes. Produce 32 bytes. El transporte admite hasta 1.048.576 bytes UTF-8 sin contar el terminador. Para claves de más de 64 bytes aplica el tratamiento de HMAC de [RFC 2104, sección 2](https://www.rfc-editor.org/rfc/rfc2104.html#section-2).
3. **Intercambio v2.** [`bo1_pake.h`](../engine/overlay/src/client/bo1_pake.h) usa la [API J-PAKE de PSA](https://github.com/Mbed-TLS/TF-PSA-Crypto/blob/tf-psa-crypto-1.1.2/include/psa/crypto_extra.h) sobre P-256 con SHA-256, con los roles `client` y `server`. Los cuatro mensajes `T5P1NXJ2` corresponden a dos rondas de [J-PAKE](https://www.rfc-editor.org/rfc/rfc8236.html). Cada mensaje lleva un número de orden y el valor aleatorio del invitado. Para retransmitir se reutiliza el mensaje ya generado.
4. **Clave de cada conexión.** `psa_pake_get_shared_key` entrega un identificador del secreto compartido. [HKDF-SHA256](https://www.rfc-editor.org/rfc/rfc5869.html) usa como sal los primeros 84 bytes de `Confirm`, desde el prefijo hasta el final del campo reservado. Así la clave queda ligada al modo, la exigencia de contraseña, el destino, el valor aleatorio del invitado y la sal de sala. Quedan fuera los 4 bytes de tiempo de emisión y los 32 bytes de cookie, que pueden cambiar al renovar la oferta. El campo `info` es `Nexo BO1 LAN v2 DTLS 1.2 AES-128-GCM`, sin terminador. PSA deriva una PSK volátil de 32 bytes que el adaptador entrega a Mbed TLS mediante `mbedtls_ssl_conf_psk_opaque`. El adaptador conserva el identificador hasta destruir el canal, sin exportar la PSK al juego.
5. **Confirmación y tráfico de aplicación.** [DTLS 1.2](https://www.rfc-editor.org/rfc/rfc6347.html) usa `TLS_PSK_WITH_AES_128_GCM_SHA256`, [código `0x00A8`, decimal 168](https://www.rfc-editor.org/rfc/rfc5487.html). Mbed TLS procesa su propia cookie y los mensajes [`Finished`](https://www.rfc-editor.org/rfc/rfc5246.html#section-7.4.9). Solo si termina correctamente la negociación y coincide el perfil se habilitan el envío y la recepción de datos de sala y de juego. El transporte descarta los datagramas de juego en claro mientras controla el socket LAN. La protección contra repeticiones está habilitada. La renegociación y los tickets de sesión están deshabilitados.

La comprobación del perfil funciona aun con el diagnóstico desactivado. El adaptador retira la MTU provisional de 1.472 bytes de la negociación y exige DTLS 1.2, la suite indicada, una expansión de 37 bytes y capacidad para 16.384 bytes de aplicación en ambos sentidos. El máximo resultante es 16.421 bytes de carga UDP, sin contar las cabeceras IP y UDP. Es un límite para mensajes excepcionales del motor. Los mensajes grandes pueden requerir fragmentación IP.

## Plazos y trabajo de red

El anfitrión procesa hasta 64 solicitudes de saludo por segundo y mantiene hasta seis negociaciones pendientes. El límite de espera de una oferta inicial es de 6 segundos. Una vez creada la conexión, J-PAKE y DTLS comparten un límite de 15 segundos. El transporte descarta la sesión tras 120 segundos sin recibir datos válidos.

La consulta de sala tiene una espera inicial de 1,6 segundos y reintentos cada 400 ms. La lista se actualiza cada segundo y los datos caducan a los 5,5 segundos. La sala admite hasta 4 jugadores en ZM y 18 en MP. El bit 7 del rango indica que el jugador todavía carga el mapa. Los niveles de MP van del 1 al 50. El cero indica que falta el rango y se usa en ZM.

El [bucle del motor](../engine/overlay/src/client/bo1_lan_engine.inl) llama a `secureTick`. El transporte admite por proceso hasta dos tareas de intercambio y dos de derivación de contraseña simultáneas en el grupo de hilos de Windows. El adaptador registra bloqueos `SRWLOCK` y variables de condición de Win32 antes de inicializar PSA, según el [contrato de sincronización de TF-PSA-Crypto](https://github.com/Mbed-TLS/TF-PSA-Crypto/blob/tf-psa-crypto-1.1.2/include/mbedtls/threading.h).

La [integración de WinSock](../engine/changes/zzzzzzzzzzzzzzzzzz_dtls_socket.patch) cifra y descifra los registros ya establecidos en las llamadas de envío y recepción. La validación de cookies, la gestión de memoria y el acceso compartido al estado también consumen CPU. La planificación de Windows, los tiempos de fotograma y la entrada simultánea de invitados pueden influir en las mediciones.

## Cómo comprobarlo

Usa la [guía de compilación](build.md#testing) para reconstruir el SDK completo y ejecutar la prueba Win32. La [validación de LAN de la versión 1.3.0](validation-1.3.0.md) distingue entre los ensayos dentro del juego y las pruebas del transporte con procesos locales. Para verificar una red física hay que repetir la partida en dos equipos distintos.

[Volver a la guía en español](guia-1.3.2.md)
