# NEXO BO1 1.4.1 · Perfil, Campaña e idiomas

## Qué se corrigió

Al continuar una partida, el punto de control restauraba la identidad antigua del jugador y datos de la conexión anterior. En Vorkuta, la sesión nueva tenía el identificador 32 y la archivada usaba el 64. Al volver a publicar ese identificador, el cliente solicitaba repetidamente el estado inicial. El punto de control podía indicar una restauración correcta aunque la partida siguiera en negro.

La restauración conserva el estado de la misión y la dificultad, pero toma la identidad y los datos de conexión de la sesión activa. Los menús consultan el alias del perfil. La actualización de nombres del motor dejó de emitir el aviso de cambio en el HUD. Los mensajes de juego se mantienen.

## Pruebas en una instalación aislada

- El módulo anterior produjo 24 reenvíos tras aplicar el punto de control. En las pruebas corregidas se observaron cero. Se verificó el avance del reloj de simulación y el nombre en el cliente, además del mensaje de restauración.
- Vorkuta cargó los puntos de control 14 y 13 con dificultad interna 2. Se probó un archivo principal ilegible con copia de respaldo válida y una espera de 95 segundos en el menú. Las pruebas usaron copias. Se compararon los dos originales byte por byte al terminar.
- Se verificaron alias de tres caracteres con guion y guion bajo. Al reanudar con la variante de audio nativo también se probó un alias con ambos signos. La prueba fallaría si el nombre de cliente restaurado difiriese del esperado.
- Las sesiones de prueba de Campaña y Multijugador dibujaron el indicador de rescate en 14 idiomas y repitieron el inicial. Se compararon las letras en cinco tamaños, de 24 a 128 píxeles. Pasaron las 150 comparaciones. Para el indicador en el mundo 3D se comprobó por separado la selección de material, la técnica y el comportamiento si falta la textura.
- En el primer inicio se detectó español latino para textos y subtítulos e inglés para las voces disponibles. Una elección previa de alemán se conservó. En la instalación sintética se omitieron 345 archivos redundantes de 1.235 y se verificaron la reparación y la restauración.
- En uso normal los errores de perfil y reanudación generan códigos de diagnóstico en la carpeta de datos activos de BO1 Local, dentro de Registros. Se comprobaron emergencia-sp.log y emergencia-mp.log, la supresión de repeticiones y la rotación al llegar a 64 KiB. Las trazas ampliadas se reservan para el entorno de pruebas.
- Quedan sin verificar una sesión en línea con dos equipos y el rescate de un compañero real en partida. La comparación visual del indicador se hizo en una pantalla de prueba dibujada por el motor.

## Compilación con audio nativo

El [instalador publicado](guia-1.4.1.md#instalar-o-actualizar) usa exclusivamente el audio nativo. Excluye el renderizador externo de 64 bits, su DLL de comunicación y libmysofa. El lanzador comprueba los siete archivos de programa incluidos en su tabla de integridad e ignora los componentes externos de audio que puedan quedar de una instalación anterior. Las herramientas de compilación y empaquetado rechazan el hash del componente que Defender bloqueó en una revisión previa.

Tras preparar las dependencias de la [guía de compilación](build.md), se puede generar la variante en un directorio nuevo y validar sus componentes con estos comandos de PowerShell. Las variables de ejemplo representan el directorio de compilación, las dependencias verificadas y un directorio de capturas del laboratorio.

~~~powershell
python -B tools/build.py $build --native-audio-only
python -B tools/package.py $build $deps --native-audio-only
python -B tools/qa/validate_images.py "$build/package/Payload" --native-audio-only
python -B tools/qa/validate_resume_runtime.py "$build/engine/src"
python -B tools/qa/validate_campaign_continue.py "$build/engine/src"
python -B tools/qa/validate_campaign_disk.py "$build/engine/src"
python -B engine/artwork/waypoints/build.py --check
python -B tools/qa/validate_revive_captures.py $capturas $procesoHistoria $procesoMP
~~~

Para comparar dos puntos de control reales, el verificador de Continuar admite la opción `--vorkuta-copies` seguida de las rutas a dos copias de prueba. Los ensayos del instalador deben ejecutarse en un directorio sintético separado del juego y de los perfiles.
