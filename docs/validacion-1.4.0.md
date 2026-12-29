# NEXO BO1 1.4.0 · Validación local

Se verificó la distribución 1.4.0 para Windows. La evaluación cubre el código de esta carpeta y las pruebas locales. No sustituye una auditoría independiente ni la prueba con varias conexiones de Internet. La instalación principal del jugador queda fuera de las pruebas de escritura.

## Cómo elegir la ruta

En el menú Jugador, **Automático** permite elegir una ruta directa o un puente. Es la opción inicial de un perfil nuevo. **Solo puente** evita que NEXO intercambie candidatos directos entre los jugadores. Selecciona esta opción antes de crear o abrir una invitación si necesitas ocultar tu dirección al otro jugador. Si el puente falla en ese modo, se pierde conectividad. La política queda fija durante la sesión.

La preferencia guardada en `mandos.ini` se conserva. Si NEXO encuentra un valor inesperado o Windows le deniega abrir el archivo, elige la opción privada. Si la clave o el archivo no existe, usa Automático. Una conexión directa revela al otro extremo la dirección de red utilizada. En un puente, el operador sigue viendo las direcciones de sus clientes, el volumen y los horarios. Consulta la [descripción de los riesgos de exposición de direcciones en ICE](https://www.rfc-editor.org/rfc/rfc8828.pdf#page=3) y el [modelo de retransmisión de TURN](https://www.rfc-editor.org/rfc/rfc8656.html).

Un enlace completo da acceso a la invitación. Compártelo por un canal privado. Si se reenvía, genera uno nuevo y revisa los participantes que ya entraron. La rotación cancela solicitudes pendientes con la invitación anterior y conserva a los invitados autenticados. Para restringir el acceso a quienes también conocen una contraseña, añade una larga, exclusiva y compartida por separado.

## Evaluación de ingeniería

Las notas son estimaciones del riesgo residual en el escenario indicado. El umbral de 8,4 exige un control específico, pruebas de funcionamiento y una limitación residual acotada. Por debajo del umbral quedan las capacidades sin validar en condiciones representativas o con riesgos importantes fuera del control local. Una nota no expresa una probabilidad de sufrir ataques. Se muestran los dos escenarios de IP por separado.

| Sistema | Antes | Ahora | Evidencia y límite |
| --- | ---: | ---: | --- |
| Cifrado de comunicaciones | 9 | 9 | J-PAKE, clave temporal por conexión, DTLS 1.2 y AES-256-GCM. El anfitrión procesa el contenido de juego. |
| Invitaciones | 8,5 | 8,7 | El enlace está ligado a versión, modo y propósito. Se cancela la admisión pendiente al rotar el enlace. Una copia completa sigue siendo transferible. |
| Contraseñas | 9 | 9 | Derivación con sal y 600 000 iteraciones, copia temporal cifrada fuera del editor y borrado de búferes. El proceso ve el texto al escribirlo. |
| LAN | 8 | 8,4 | Filtro de versión exacta, etiquetas de sala, cookies, confirmaciones acotadas y transporte cifrado. La búsqueda es pública y las salas sin clave carecen de identidad verificable. |
| Online | 8 | 8,4 | Separación por sesión, rutas y admisión autenticada, pruebas locales con pérdida y cambio de ruta. Las interrupciones de un proveedor y la calidad de Internet quedan fuera de la prueba. |
| Manipulación de paquetes | 8,5 | 8,8 | Autenticación y control de repeticiones por canal. El puente rechaza campos ambiguos. Un participante autorizado aún puede enviar acciones inválidas que el juego debe validar. |
| Privacidad de IP directa | 4 | 4 | Se reducen los candidatos innecesarios en el enlace. El par necesita conocer la dirección de destino. No se puede cumplir la meta manteniendo la ruta directa. |
| Privacidad de Solo puente | 8 | 8,5 | Sin cambio a una ruta directa al fallar el puente. Pruebas de selección y aislamiento local. El servicio conoce las IP. |
| DDoS | 6 | 6,5 | Presupuestos por fuente y globales, negociación diferida y colas limitadas. La saturación del acceso a Internet exige mitigación antes de llegar al equipo. |
| Perfiles y estadísticas | 8 | 8,4 | DPAPI por usuario de Windows, migración de perfiles, validación del destinatario de recompensas y de la conexión. Un usuario que controla la misma cuenta sigue teniendo acceso local. |
| Instalador y DLL | 7 | 8 | Comprobación de contenido, rutas, sustituciones y diez componentes privados. Falta una firma de editor de confianza. La biblioteca Bink de la instalación original queda fuera de esa lista. |
| Trampas e inyección | 4 | 5,5 | Carga restringida, mitigaciones de Windows donde están disponibles y comprobaciones del anfitrión. El cliente y el anfitrión siguen bajo el control de sus dueños. |
| Estabilidad y cierres inesperados | 7 | 7,8 | Pruebas de cambios de idioma, archivos dañados, cambios de ruta y restauración. Faltan sesiones largas de juego real, distintos controladores y equipos remotos. |

Los objetivos pendientes requieren medidas distintas. Para proteger la IP del otro jugador se usa Solo puente. Para reducir la saturación se necesita capacidad y filtrado del proveedor. Para acreditar la distribución hace falta firmar con una identidad verificable. Para elevar la resistencia a trampas se necesitaría autoridad independiente del cliente y del anfitrión. La estabilidad requiere sesiones prolongadas en Campaña, MP y Zombis, con pantalla dividida y equipos distintos.

Para interpretar esos límites, consulta [DTLS](https://www.rfc-editor.org/rfc/rfc9325.html), [CISA sobre denegación de servicio](https://www.cisa.gov/sites/default/files/publications/understanding-and-responding-to-ddos-attacks_508c.pdf), [carga de bibliotecas en Windows](https://learn.microsoft.com/en-us/windows/win32/dlls/dynamic-link-library-security), [mitigaciones de proceso](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-setprocessmitigationpolicy) y [protección de datos del usuario](https://learn.microsoft.com/en-us/windows/win32/api/dpapi/nf-dpapi-cryptprotectdata).

## Qué se comprobó

- Se compilaron juntos los protocolos de 1.3.12 y 1.4.0. En MP y Zombis, ambos rechazaron los anuncios LAN, las consultas por IP y las listas de sala de la otra edición. Se aceptaron los equivalentes de la misma edición. En Online se comprobó que las tramas anteriores no abren una sesión y que MP y Zombis usan rutas distintas. Estas pruebas se limitan a los clientes y protocolos examinados. No autentican a distancia el programa de otro jugador ni impiden que lleguen paquetes a la tarjeta de red.
- Se simuló el puente local con UDP directo bloqueado. Con 17 invitados de MP se confirmó la lista entre 2,140 y 3,391 segundos después de pegar el enlace. Con 3 de Zombis se confirmó entre 1,344 y 1,563 segundos. Cada invitado completó 48 intercambios cifrados. Son tiempos de entrada al lobby. El ping durante una partida en Internet queda por medir.
- Con UDP directo bloqueado y un invitado por prueba, el puente de laboratorio mantuvo 265 intercambios por modo. Transcurrieron 132,031 segundos en MP y 132,062 segundos en Zombis entre el primero y el último. La invitación venció al minuto y la sesión siguió activa. Esto comprueba la separación entre la caducidad de la invitación y la sesión en ese intervalo.
- Se ejercitaron las rutas mixta, directa y de relevo, la interrupción del puente, la pérdida del mapeo, la rotación, la caducidad, el reintento y el rechazo de mensajes alterados o repetidos. El límite de tráfico se probó con datos sintéticos locales.
- Se validaron la edición y eliminación de contraseñas, los límites de 1, 64, 65 y 1 048 576 bytes en la derivación y el rechazo del exceso. El teclado se probó en Win32 MP y Zombis con portapapeles simulado.
- Se probó la propiedad de los premios de MP con cambios de conexión, perfiles guardados y exclusión de administradores y partidas no válidas. Falta contrastar todos los desafíos y recompensas con partidas de referencia.

## Instalador para Windows

La distribución de `Nexo-BO1-1.4.0.exe` ocupa 68 196 864 bytes. Su SHA-256 es `bca4dc8121e1cca055440e1372073977f03ed5a5f114c89ebf940901d11786e7`. Un hash permite comparar dos copias. El instalador carece de firma Authenticode.

Se instaló la base sin traducciones opcionales en un entorno aislado. Luego se agregó solo español latinoamericano, se desmarcó sin perder archivos y se revirtieron ambas operaciones por separado. Se comprobó que seleccionar todos respeta los idiomas originales, incluso cuando solo hay una pista instalada. La selección se aplica a la copia elegida y no elimina paquetes anteriores.

El instalador se probó con 14 catálogos de 112 cadenas. Se comprobaron las dimensiones de los controles de la ventana principal en seis escalas entre 80 % y 200 %. Se generaron 84 capturas de los estados y diálogos en el equipo de prueba. Estas comprobaciones no sustituyen probar cada combinación de fuente, pantalla y versión de Windows.

El verificador comprobó las longitudes y huellas de 1 203 recursos. En la prueba con archivos originales simulados instaló 809 de los 1 154 archivos del juego, omitió 345 cubiertos por la instalación y conservó los componentes de NEXO. Pasaron las comprobaciones de reparación y restauración con inventario variable. El lanzador rechazó dos rutas de directorios redirigidas. También se probaron 24 casos de instalación incompleta y la recuperación de los componentes de audio e idioma.

## Alcance de la traducción

La [comprobación de archivos internos](../tools/qa/check_game_text.py) leyó 72 archivos de zonas en inglés, sin omisiones. Cada uno de los 13 paquetes tiene las 10 481 claves de interfaz detectadas, con sus argumentos originales. Contando textos adicionales hay 11 444 entradas por paquete. Los subtítulos suman 3 766 por idioma, de los que 3 611 son diálogos y 155 pertenecen a cinemáticas. Se comprobó la estructura de las 48 958 entradas de subtítulos. El atlas de fuentes construido tiene 5 025 glifos en seis páginas.

En la copia aislada arrancaron los menús de Campaña y de Multijugador. Se verificaron 14 opciones de subtítulos y se resolvieron 155 referencias de video con sus tiempos. El motor comprobó el ajuste de 3 611 diálogos por cada uno de los 13 idiomas traducidos, sin desbordes detectados en las condiciones de la prueba. El proveedor retiró archivos dañados, incluso con el mismo tamaño, y volvió a reconocerlos tras recuperarlos. Las pruebas de DLC incluyeron retirar y restaurar el parche de Moon en el entorno temporal.

La interfaz se separa de las voces y los subtítulos. Los paquetes traducidos son español latinoamericano, francés, alemán, italiano, portugués de Brasil, neerlandés, turco, polaco, ruso, ucraniano, coreano, japonés y chino simplificado. El inglés procede de la instalación. El castellano de España se ofrece solo cuando se detecta su contenido original. El selector del instalador es independiente del juego. No se suministran pistas de voz.

Se usó traducción automática local con correcciones posteriores. En doce idiomas quedan 22 029 entradas de subtítulos fuera de la revisión individual registrada. También falta revisión lingüística de interfaces y verificación visual en contexto. Los contadores incluyen nombres propios, códigos, signos y cadenas que pueden coincidir con el inglés. Una cobertura completa de identificadores no demuestra calidad lingüística ni que se hayan visto todas las pantallas. La revisión lingüística sigue abierta.

## Repetir las pruebas

Desde la raíz del repositorio, usa la [guía de compilación](build.md) para preparar las dependencias y sustituye las rutas de ejemplo. Las pruebas con escritura se ejecutan en carpetas de laboratorio. La prueba del instalador con la opción `--retail` requiere una copia limpia de la carpeta sintética `Control Final` con `entorno.test` junto a `Build`, como indica [el verificador de instalación](../tools/qa/validate_setup_languages.py).

```powershell
python -B tools/qa/validate_release_isolation.py
python -B tools/qa/validate_text_guard.py
python -B tools/qa/check_game_text.py "$juego/zone/English" --strict
python -B tools/qa/validate_language_packs.py "$build/engine/src" --english-root "$juego"
python -B tools/qa/validate_images.py "$candidato/package/Payload"
python -B tools/qa/validate_provider_live.py "$juego" "$build/languages"
python -B tools/qa/validate_keyboard.py "$build/engine"
python -B tools/qa/validate_secure_lan.py "$build/dtls/install"
python -B tools/qa/validate_bridge.py "$build/dtls/install" --soak
python -B tools/qa/validate_mp_store.py "$build/engine/src"
python -B tools/qa/validate_installer_integrity.py --build "$candidato/package/Build" --retail
```

Consulta los [detalles del protocolo](seguridad-lan.md), las [pruebas de ingreso](../tools/qa/validate_ingress.py), las [pruebas de puente](../tools/qa/validate_bridge.py) y la [comprobación de módulos privados](../tools/qa/validate_images.py).
