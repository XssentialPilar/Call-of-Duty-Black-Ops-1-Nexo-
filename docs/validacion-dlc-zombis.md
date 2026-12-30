# Zombis y detección de DLC en NEXO BO1 1.4.2

Caso de referencia [#2](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/issues/2). El informe describe la desaparición de los mapas en Windows 10. La reproducción local cubre una forma de llegar al mismo resultado. Para confirmar la causa en ese equipo hace falta una prueba allí.

## Cómo distinguir una demora de una instalación incompleta

Al iniciar, el motor encarga la comprobación de los archivos a un hilo en segundo plano. El televisor del menú de Campaña y Zombis funciona como un nivel local. La versión anterior dejaba de consultar los resultados cuando ese nivel pasaba a estar activo. Si la comprobación terminaba tarde, los indicadores de los paquetes podían quedarse desactualizados.

La corrección vuelve a consultar el inventario cada medio segundo en el menú principal, incluida la pantalla del televisor. Solo lo hace el hilo principal del primer jugador local. El proveedor reintenta lecturas interrumpidas, aunque el archivo conserve su fecha. La zona localizada se valida según el idioma que utiliza el motor para cargar archivos, que puede ser distinto del idioma visible de los textos.

## Diferencias entre instalaciones

| Archivo | Orden de búsqueda y verificación |
| --- | --- |
| Mapa y parche FF | Primero `zone/common`. Si falta el archivo, se busca el mismo nombre en la carpeta de idioma montada. Cada uno conserva su propia identidad. |
| Zona localizada FF | Se usa el prefijo de arranque en la carpeta montada y se valida el identificador interno del mapa. La opción austriaca utiliza la carpeta alemana. Elegir español latino para la interfaz no exige una carpeta de mapas en español latino. |
| Archivos IWD compartidos | Se busca cada `iw_26.iwd` a `iw_41.iwd` en `main` y, si falta, en `main_shared`. Los archivos de cada paquete aportan recursos tanto a Zombis como a Multijugador. |
| Mapas clásicos | Cada uno necesita sus propios FF y los IWD comunes. Con tres mapas válidos se pueden usar esos tres en el selector. Solo se anuncia el paquete clásico completo cuando se verifican los cuatro. Puede quedar una fila vacía en el menú original. |

El proveedor comprueba primero la huella SHA-256 del contenedor de referencia cuando coincide el tamaño. Si cambia el empaquetado, verifica el contenido descomprimido. En FF compara el XFile completo. En IWD verifica las entradas, tamaños, CRC, forma de almacenamiento del audio y huellas del contenido en un orden estable. Los cálculos de los archivos compartidos y de los FF sin prefijo se realizan en segundo plano.

Un archivo principal ilegible o dañado impide utilizar la copia secundaria de ese mismo nombre. Cambiar el nombre de un archivo ajeno al mapa tampoco lo valida. Esta versión admite variantes de empaquetado del contenido de PC conocido. Una revisión con datos distintos requiere una muestra de referencia comprobada y pruebas de carga. NEXO no descarga, completa ni distribuye DLC.

Para revisar una instalación, comprobar que el juego usa el directorio que contiene los DLC, que los paquetes adquiridos terminaron de instalarse y que el instalador de NEXO dejó juntos los módulos correspondientes. Mantener los archivos compartidos de ambas modalidades. Si un mapa sigue ausente, comprobar los archivos originales con el proveedor del juego antes de repetir la prueba en el menú. No hace falta borrar el perfil ni las partidas.

## Doblajes y contenido descargado

La DLL busca archivos localizados en `main`, `main/<idioma>`, `main_shared` y `main_shared/<idioma>`, en ese orden. Dentro de cada carpeta tienen prioridad los IWD posteriores. La ruta de las voces dentro del archivo debe coincidir con su idioma. La presencia de menús o subtítulos traducidos no aporta evidencia de audio.

El hilo de verificación comprueba las entradas ZIP, los paquetes de audio T5 y su CRC. Cuenta rutas únicas y exige al menos 32 por cada familia base y por cada uno de los cuatro personajes de Five y Kino. Comprueba por separado las facciones de MP. Este umbral descarta bancos de correcciones que contienen unos pocos diálogos del juego base. Es una comprobación de cobertura. No certifica cada línea ni su interpretación en todas las ediciones.

Para los escenarios adicionales se comprueba el reparto por separado. Luna requiere además el quinto grupo de voces, las radios y `xcomp`. Si faltan grupos, se conserva el audio montado para ese escenario. La disponibilidad del mapa depende de sus archivos de juego. Un doblaje adicional incompleto no debe retirar un mapa que funcionaba con las voces originales.

El selector guarda por separado la elección manual de cada pista y la opción automática. Si se cambia de subtítulos mientras un banco de voces está en revisión, al volver a estar disponible se recupera la selección de voces. La lista se actualiza en los menús. Una línea ya en reproducción nunca debe continuar con bloques de otra versión del archivo.

En Multijugador se filtran las arenas y la tabla CSV de mapas. Al cambiar el inventario se busca el mapa por su nombre interno y se recalculan los índices. Si desaparece la selección, el filtro de mapas vuelve a Todos y se busca un mapa disponible. Justo antes de iniciar se vuelve a consultar la zona localizada y la identidad de los archivos del DLC.

## Diagnóstico para soporte

Desde el repositorio, ejecutar [el inventario de solo lectura](../tools/qa/Measure-ZombiesDlc.ps1) en PowerShell con la ruta del ejecutable que realmente abre el juego. En Steam puede ser `NexoBO1.exe`. Si la política del equipo impide ejecutar el script, conservar esa configuración.

```powershell
.\tools\qa\Measure-ZombiesDlc.ps1 -GamePath 'D:\Juegos\Black Ops\BlackOps.exe'
```

La salida distingue archivos ausentes, bloqueados, denegados y de tamaño distinto. Muestra el idioma solicitado, los prefijos encontrados y las versiones y huellas de los módulos. Para comparar dos distribuciones se puede agregar `-HashDlc`, que lee los archivos completos y puede tardar varios minutos. El script no inicia el juego, no transmite datos y no imprime rutas personales. Revisar la salida antes de compartirla. Un tamaño distinto por sí solo no indica corrupción. El inventario estático tampoco confirma qué idioma terminó montando el motor.

## Reproducción aislada

Usar una copia de pruebas independiente, con archivos del juego propios, configuración y perfil temporales. El instalador no distribuye mapas. Las pruebas de retirada y restauración solo se realizan en esa copia.

1. Preparar el ejecutable de prueba **NexoCheck.exe**, los módulos correspondientes y el marcador **nexo-isolated-menu-test.flag**. Usar un perfil local temporal como se describe en [las pruebas de menús](../tools/qa/menu_sweep.md).
2. Para reproducir la demora, dejar temporalmente fuera de la carpeta de pruebas los ocho archivos `zombie_*_patch.ff` de **zone/common**. Mantener los IWD y los paquetes de idioma. En la prueba de independencia de modos dejar fuera también los doce archivos de arena `mp_*.ff` de los DLC enumerados en [el inventario](../engine/overlay/src/win32/bo1_addons.h).
3. Configurar las variables que siguen en la consola de pruebas. Para una comparación con el ejecutable anterior omitir NEXO_QA_ZM_MAP y usar **back** en lugar de **zm**. Restaurar los parches después de que aparezca el televisor. Para probar el cambio con el selector abierto, esperar a que figure **levels_zombie** en el registro y a que se abra la lista. Restaurar siempre los archivos al terminar.

```powershell
# Consola abierta en la copia desechable
$env:LOCALAPPDATA = (Get-Location).Path
$env:BO1_N4_QA = '1'
$env:BO1_MENU_TRACE = 'splitpads'
$env:BO1_QA_PAD_MATCH = 'zm'
$env:BO1_QA_VIRTUAL = '1'
$env:NEXO_QA_ZM_MAP = 'zombie_cosmodrome'
Start-Process -FilePath .\NexoCheck.exe -WorkingDirectory (Get-Location).Path -WindowStyle Hidden -Wait
```

4. Repetir con `zombie_coast`, `zombie_temple`, `zombie_moon`, `zombie_cod5_prototype`, `zombie_cod5_asylum`, `zombie_cod5_sumpf` y `zombie_cod5_factory`. Conservar las capturas y el identificador de proceso del módulo de historia de cada ejecución. La prueba usa las opciones del selector y confirma la selección con el mando del anfitrión.
5. En una consola distinta, desde la raíz del repositorio, asignar a `$lab` la ruta de esa copia y a `$processIds` los ocho identificadores de proceso. Usar el prefijo real de las zonas instaladas. Para revisar una sola ejecución, pasar su identificador y omitir `--all-dlc`.

```powershell
python -B tools/qa/validate_zombies_picker.py $lab @processIds --prefix en --all-dlc
python -B tools/qa/test_zone_checks.py
```

Para la prueba parcial retirar únicamente `zombie_cod5_prototype_patch.ff` de la copia aislada, entrar en Der Riese y comprobar que el selector omite Nacht der Untoten. Verificar el proceso con `--partial-classics` en lugar de `--all-dlc`. El verificador exige que el bit del paquete completo esté apagado. Restaurar el parche al terminar.

El verificador exige que se publique el paquete solicitado, que el anfitrión confirme y que se carguen la zona principal y su zona localizada. Revisa la entrada en partida, los cuatro mandos, la precarga de las texturas seleccionadas, las capturas y el cierre. Cuenta por separado las referencias que el motor declara sin resolver. Para inspeccionar la lista completa, ejecutar `tools/qa/validate_zone_run.py` con el proceso y el mapa.

## Detección y precarga

Un mapa visible y jugable puede llegar a la primera imagen con texturas pendientes. En Der Riese se reprodujo el corte de 6,5 segundos con trabajo en curso. Si se completa al menos un cuarto de la cola inicial y sigue habiendo avances, el motor puede usar el resto del tiempo de precarga hasta el límite existente de 12 segundos, o 16 en el modo de espera completa. Cuando termina antes, entra directamente en partida. Conserva el corte tras 650 ms sin avances, la cancelación y los controles de memoria.

Para verificar los plazos con un reloj simulado, ejecutar `python -B tools/qa/test_zone_preload.py $build/engine/src`. En la partida real, comparar `readyHints` con `preloadHints` y revisar `pending`. Estos contadores cubren el conjunto seleccionado por el motor y su presupuesto de memoria, no todos los recursos que pueden utilizarse durante una partida.

## Controles negativos

- Con el archivo de texturas compartidas `iw_26.iwd` ausente, Ascensión no debe ofrecerse. Ese archivo contiene parte del cielo de la escena. Retirar solo las arenas de Multijugador debe permitir jugar en Zombis.
- Para probar un bloqueo de lectura temporal en el parche de Luna, usar `python -B tools/qa/validate_provider_live.py $game $build/languages`. El verificador crea copias independientes en una carpeta temporal. Debe detectar el archivo válido al liberarlo y rechazar la copia alterada después de liberar el mismo bloqueo.
- Ejecutar `python -B tools/qa/validate_language_packs.py $build/engine/src --english-root $game` sobre un árbol expandido y una instalación inglesa. La prueba simula el montaje austríaco con la carpeta alemana y rechaza una zona con la identidad de otro mapa.
- Ejecutar `python -B tools/qa/validate_content_ff.py $game $build` para comprobar los FF originales, otras compresiones, relleno, datos alterados y flujos incompletos.
- Ejecutar `python -B tools/qa/validate_iwd_live.py $game $build/languages` para probar la DLL con los IWD de Luna en ambas carpetas, cambios de empaquetado y contenido alterado. Las pruebas crean sus propias copias temporales.
- Con todos los DLC instalados, ejecutar `python -B tools/qa/validate_provider_live.py $game $build/languages --all-maps`. La prueba copia los 44 archivos a un directorio temporal y requiere unos 4 GB libres. Simula la máscara de zonas localizadas del motor para comprobar por separado la selección física de los 12 mapas de Multijugador y los 8 de Zombis.
- Para comprobar los 15 bancos de la edición inglesa completa, ejecutar `python -B tools/qa/validate_speech_live.py $game $build/languages`. Se necesitan copias temporales independientes. La prueba retira y restaura los bancos que contienen voces, consulta muestras reales y verifica el aislamiento de los escenarios. No reproduce las voces.
- Para validar la sala de MP, usar únicamente la copia de laboratorio con los indicadores de mandos virtuales anteriores, `BO1_QA_NAV_MP=1`, `BO1_QA_PAD_MATCH=mp` y `NEXO_QA_MP_DLC=1`. Comenzar con `iw_26.iwd` válido únicamente en `main_shared`. Al registrar `MP DLC selected`, crear un archivo parcial de ese nombre en `main` sin sobrescribir ningún archivo. Cuando aparezca `MP DLC withdrawn`, retirar únicamente esa copia parcial. Comprobar `MP DLC restored` y la entrada efectiva en Stadium con `python -B tools/qa/validate_zone_run.py $lab $pidMp mp mp_stadium --prefix en`.
