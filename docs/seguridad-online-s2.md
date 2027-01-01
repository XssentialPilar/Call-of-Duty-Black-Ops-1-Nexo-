# Seguridad de Online en NEXO BO1

La actualización de NEXO BO1 1.4.2 usa el protocolo `1.4.2-s2`. Descarga el instalador actualizado en cada PC, aunque ya tengas la primera edición de 1.4.2. Los enlaces antiguos y las salas LAN anteriores son incompatibles.

## Cómo abrir una sala

1. Elige la ruta en **Jugador** antes de crear la sala o de pegar la invitación. En **Automática**, los dos equipos pueden conocer sus IP públicas después de autenticarse. Para jugar con desconocidos o transmitir en directo, selecciona **Solo ruta privada** antes de conectar. Cambiar la opción después no puede retirar una IP ya compartida.
2. Configura una contraseña larga y exclusiva antes de compartir el enlace. Envíala por un canal independiente. Sin contraseña, quien posea el enlace vigente puede solicitar acceso. El nombre que se muestra en la sala no demuestra una identidad.
3. Copia el enlace en **F1** y envíalo en privado. La vigencia inicial es de 60 segundos. Si eliges mantenerlo hasta la partida, también caduca al empezar. Al cambiar o quitar la contraseña se invalida el enlace anterior.
4. Cuando estén todos, elige **Bloquear sala**. Las sesiones ya autenticadas continúan. Para admitir a otra persona, elige **Abrir con otro enlace** y comparte la nueva invitación solo con ella.
5. Para expulsar a un invitado, selecciónalo y confirma en F1. NEXO comprueba la sesión antes de quitarle la plaza y cierra la admisión. Una sesión expulsada no recupera el acceso con el enlace anterior. Alguien que reciba las credenciales nuevas puede crear otra identidad de sesión.

## Qué puede ver cada parte

| Parte | Acceso |
| --- | --- |
| Servicio de señalización | Ve la IP de origen de cada conexión, un canal opaco, identificadores de entrega, tiempos y volúmenes. Los mensajes de sala y los candidatos de conexión viajan cifrados. |
| Anfitrión e invitado en ruta automática | Pueden conocer la dirección del otro al negociar UDP, incluso si acaban usando un retransmisor. El anfitrión procesa el contenido de la partida. |
| Invitado o anfitrión con ruta privada | La conexión correspondiente utiliza solo el puente. NEXO no inicia ICE, STUN ni TURN para esa conexión. Si falta el puente, no intenta UDP directo. |
| Otros invitados | El motor ve puestos sintéticos. Cada invitado intercambia tráfico con el anfitrión. No se establece una conexión directa entre invitados. Los textos que escribe un jugador, como su alias, siguen visibles según las reglas del juego. |

Ambas rutas necesitan el puente para iniciar una conexión de Internet. La sala automática puede pasar a UDP después de verificar versión, invitación y contraseña, si se configuró. TURN sigue siendo opcional en modo automático. La preferencia privada de cualquiera de las partes tiene prioridad.

## Protecciones de la compilación

- **Admisión.** El enlace contiene un identificador aleatorio y un secreto de 256 bits. Las claves de señalización se separan mediante HKDF-SHA256. Las envolturas de aplicación usan AES-GCM dentro de WebSocket seguro. La contraseña se procesa con PBKDF2-HMAC-SHA256 y una sal de sala. La entrada de J-PAKE queda ligada a cada invitado y a la invitación mediante HMAC y HKDF. Los candidatos se envían dentro de la sesión DTLS autenticada.
- **Transporte.** [wolfSSL 5.9.6](https://github.com/wolfSSL/wolfssl/releases/tag/v5.9.6-stable) negocia exclusivamente [DTLS 1.3](https://www.rfc-editor.org/rfc/rfc9147.html). El perfil exige X25519 efímero y una clave por sesión derivada mediante J-PAKE y HKDF-SHA384. La clave compartida de J-PAKE permanece en TF-PSA. NEXO borra su copia temporal de la clave de sesión al completar la negociación o al desechar el canal. Se comprueban la versión, el grupo, la suite `TLS_CHACHA20_POLY1305_SHA256` y un identificador de conexión de ocho bytes. Se desactivan la negociación de versiones anteriores, los tickets y el envío anticipado de datos (0-RTT). El intercambio efímero protege el contenido de la partida grabada frente a una filtración posterior del enlace. La protección de los mensajes iniciales que usan solo el secreto del enlace tiene otro alcance. Un CID no autoriza por sí mismo un cambio de dirección.
- **Carga inicial.** El puente y el protocolo de admisión comprueban pruebas de retorno antes de asignar el estado de negociación correspondiente. wolfSSL exige una cookie en el mensaje HelloRetryRequest de DTLS 1.3 tras el intercambio J-PAKE. Se admiten como máximo cuatro negociaciones pendientes y se respetan las plazas libres. Los presupuestos por origen y globales son independientes de los del juego.
- **Motor.** El filtro de entrada limita comandos OOB según el sentido, comprueba los datos de conexión, nombres, tamaños e índices de fragmentos y acota el reensamblado. La validación del contenido comprimido de cada estado de juego sigue dependiendo del decodificador del motor.
- **Tráfico.** Los fragmentos del canal de juego usan 1088 bytes. Cada datagrama que NEXO entrega a ICE tiene como máximo 1180 bytes, incluida la cabecera de NEXO. El transporte externo añade sus propias cabeceras. El anfitrión regula los envíos UDP por destino y en conjunto. Descarta la cola atrasada más de 64 ms para evitar ráfagas tras una pausa.
- **Binarios.** El empaquetador comprueba ASLR, DEP, tabla de CFG y cookie de pila en los módulos compilados por el proyecto. El lanzador verifica las huellas de las dependencias privadas. El instalador coteja tamaño y SHA-256 de los archivos. Estas comprobaciones no sustituyen una firma de distribuidor ni certifican los componentes externos del juego.

### Controles antitrampas y privacidad

En sesiones de red, el anfitrión comprueba la admisión, descarta muestras repetidas o fuera de la ventana temporal y valida el inventario y la distancia del ataque cuerpo a cuerpo. La simulación local del anfitrión conserva el control del vehículo. Cada jugador tiene límites independientes para los mensajes, menús, cambios de perfil y otras órdenes. Estas reglas se aplican en Multijugador y Zombis. No modifican el progreso de Campaña.

Una conexión cifrada verifica la sesión. Por sí sola no acredita que el otro jugador use un ejecutable intacto. Un anfitrión modificado controla su propia simulación. Los controles tampoco identifican por sí solos la asistencia de puntería externa. El módulo no inspecciona otros procesos ni aplica sanciones permanentes.

El lanzador restringe la búsqueda de bibliotecas y verifica dependencias privadas. La comunicación de audio entre procesos usa memoria anónima con acceso explícito para el proceso hijo. El registro de emergencia admite solo códigos internos y descarta el texto libre. Se retiró la contraseña del mensaje de rechazo de conexión del motor.

Los controles locales limitan el trabajo de cada PC. Si el tráfico satura la conexión antes de llegar al equipo, la mitigación requiere al proveedor de red o al servicio que recibe el tráfico. La ruta privada depende de la disponibilidad y de los límites del puente.

## Comprobaciones locales

La [guía de compilación](build.md) incluye las pruebas de perfil DTLS, sala, caducidad, reintentos, conexión mixta, pérdida de UDP, TURN local, cupos, fragmentación y binarios. Las pruebas de bucle local no acreditan el comportamiento de un router doméstico, la disponibilidad del servicio público ni la compatibilidad con todos los mapas.

Resultados de la compilación local `1.4.2-s2` con clientes de prueba y servicios de red simulados en el mismo equipo.

| Prueba | Resultado observado |
| --- | --- |
| Sala completa por el puente y por TURN local | Se autenticaron 17 invitados en Multijugador y 3 en Zombis. Cada uno completó 48 intercambios. |
| Dos invitados con distintas preferencias | En ambos modos, uno completó 48 intercambios por UDP y el otro 48 por el puente privado. |
| Cortes de UDP en ruta directa | En la ejecución final, ambos extremos recibieron 540 de 540 mensajes en los dos modos. El máximo intervalo entre mensajes recibido por el invitado fue de 141 ms. |
| Cortes de UDP con TURN local | El anfitrión recibió 540 de 540 en ambos modos. El invitado recibió 539 en Multijugador y 540 en Zombis. La pausa máxima del invitado fue de 140 ms. |
| DTLS 1.3 | Se recuperó un Finished perdido y se rechazaron claves y contextos de sesión incorrectos. Se comprobaron cargas útiles de 1 a 16 354 bytes, incluida la entrega por una ruta alternativa. |
| Reglas del anfitrión | Pasaron 786 comprobaciones de la política de juego. |
| Entrada al motor | Pasaron las 344 comprobaciones de comandos, formatos y límites de paquetes. |
| Compatibilidad | La versión 1.3.12 y la primera edición de 1.4.2 quedaron aisladas de la revisión nueva en ambos modos. |
| Carga de archivos | Los siete binarios propios pasaron la verificación. El lanzador rechazó 24 instalaciones incompletas. La carga de ambas DLL del motor con la biblioteca de vídeo del juego pasó con las dos configuraciones de audio. |

Queda por comprobar una partida real entre redes independientes en ambos modos, con cambio de puerto NAT, pérdida del puente y reconexión. También hay que comprobar los vehículos, la incorporación a partidas en curso y el audio con dispositivos físicos. Para verificar la privacidad, los participantes deben elegir la ruta antes de crear la conexión. Conviene repetir la prueba con la configuración privada elegida solo por el invitado y luego solo por el anfitrión.

## Comprobación de Campaña

En INTEL, selecciona un expediente y comprueba el recuento de piezas de la misión. Amplía con la rueda o con los gatillos del mando, desplázate con el ratón o con la cruceta y recupera la vista inicial con Inicio o pulsando la palanca derecha. Las partes tapadas dependen de las piezas recogidas. El visor mantiene la proporción del documento al cambiar la resolución.

Las pruebas de lectura abarcaron 14 documentos, 42 piezas y 1423 filas de tachaduras. Tres filas de Hue City, WMD y POW tenían coordenadas incoherentes. Se ajustaron por estimación únicamente para esas filas. Falta comprobar su alineación en pantalla dentro del juego.
