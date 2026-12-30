# Audio de Windows en NEXO BO1

## Uso

[NEXO BO1 1.4.2](guia-1.4.2.md#instalar-o-actualizar) reproduce el sonido mediante XAudio2. El lanzador ignora los componentes de audio externos que puedan quedar de una versión anterior. Elige tus audífonos, televisor o altavoces como salida predeterminada de Windows. Puedes cambiarla con el juego abierto. En pantalla dividida puedes [asignar una salida a cada jugador](play.md#player-display-and-audio).

NEXO lee el volumen y el silencio del dispositivo. La mezcla conserva los controles de volumen del juego. El proceso no escribe el volumen, el silencio ni la configuración de altavoces de Windows. En la configuración automática, si Windows presenta dos canales, el juego conserva la mezcla estéreo. Configura el dispositivo en Windows si físicamente admite más canales. La cantidad de conectores por sí sola no determina la distribución recibida por el motor.

## Doblajes

Sal de la partida y de la sala. Abre **Ajustes → Idioma → Voces** para elegir entre los doblajes de tu copia del juego. Los paquetes de traducción de NEXO incluyen textos y subtítulos. Para agregar voces, instala el doblaje original en la misma copia del juego.

NEXO revisa los archivos de voces en segundo plano mientras estás en los menús. Si tu doblaje preferido está en proceso de descarga, puedes cambiar los subtítulos sin perder la selección de voces. Si faltan voces de un escenario adicional, el juego conserva para ese escenario el audio que cargó al iniciar. [Detalles de la detección](validacion-dlc-zombis.md#doblajes-y-contenido-descargado).

## Perfiles, disparos y pantalla dividida

El motor conserva los perfiles nativos QUIET y LOUD y el control Sound Occlusion. NEXO eliminó el limitador adicional y el aumento fijo del volumen maestro. Cada salida comienza al 100 % y respeta los ajustes guardados. Una ganancia manual muy alta puede saturar la mezcla.

La ecualización de los eventos de disparo distingue el arma propia y los disparos que llegan desde el entorno. El filtro ajusta las bandas de 54, 112 y 305 Hz. El procesamiento conserva las fuentes de voz, música e interfaz fuera de esta ecualización. No se fabrica una copia de graves para el canal LFE.

Con salidas independientes, el juego evalúa la obstrucción para cada cámara. La salida compartida conserva un único punto de escucha por sonido. Una misma señal compartida no proporciona cuatro perspectivas físicas independientes. Los envíos de XAudio2 usan [filtros por destino](https://learn.microsoft.com/en-us/windows/win32/api/xaudio2/nf-xaudio2-ixaudio2voice-setoutputfilterparameters) cuando están disponibles.

## Qué detecta el motor

Un hilo de control consulta el dispositivo de reproducción predeterminado de Windows para juegos, con respaldo en el de multimedia. Lee mediante `GetMixFormat` la frecuencia, el número de canales, la máscara de altavoces y el formato de la mezcla compartida. La profundidad de bits de esa mezcla puede diferir de la resolución del convertidor físico. El motor consulta el volumen y el silencio con `IAudioEndpointVolume`. Los valores desconocidos se registran como `-1`.

La consulta periódica tarda aproximadamente 800 ms entre muestras. Ante un cambio de identidad o de formato se exige una segunda lectura coincidente 160 ms después. Mover el volumen o silenciar el dispositivo conserva las voces y los efectos. Si XAudio2 indica una pérdida crítica, su callback solo señala el fallo. El siguiente cuadro del hilo principal espera al trabajo de sonido anterior y reconfigura la salida.

Antes del cambio normal, se prueba el nuevo destino usando su identificador de Windows. El motor pide el formato predeterminado y, si falla, intenta 48 kHz y finalmente estéreo a 48 kHz. El banco de sonidos y sus efectos conservan su reloj de 48 kHz. El registro `Audio master` indica la configuración realmente aceptada por XAudio2. Puede diferir de `Windows audio` si se requiere una alternativa.

El cambio puede causar una pausa audible. La reanudación conserva la posición de voces PCM y ajusta las voces MS ADPCM al inicio de un bloque. Los sonidos WMA pueden reiniciarse. Si el dispositivo queda invalidado sin reemplazo válido, se liberan las voces y pueden perderse sonidos en curso. NEXO vuelve a intentar abrir la salida tras 250 ms, 500 ms, 1 s, 2 s y después cada 4 s. Un destino distinto reinicia esa espera. La recuperación se procesa cuando el juego puede actualizar el sonido.

## Validación

La prueba `tools/tests/endpoint.cpp` usa formatos y eventos sintéticos. Comprueba cambios de identidad y formato, silencio, tratamiento de errores, reintentos durante el desbordamiento del reloj y posiciones de reproducción. La segunda prueba ejecuta el cambio de salida de NEXO con una interfaz de audio simulada. Cubre un destino ocupado, la conservación de dos búferes en orden, el cambio de frecuencia, la pérdida de la salida y la recuperación después de un fallo de inicialización.

Para ejecutar ambas pruebas abre una consola de herramientas de Visual Studio desde el repositorio.

```bat
cl /nologo /EHsc /std:c++20 /O2 /W4 /permissive- tools\tests\endpoint.cpp ole32.lib
endpoint.exe
cl /nologo /EHsc /std:c++20 /O2 /W4 /permissive- tools\tests\endpoint_rebind.cpp
endpoint_rebind.exe
```

La validación física requiere probar el equipo de destino. Esta es la lista de comprobación manual.

1. Inicia Campaña y Multijugador con salidas estéreo y multicanal. Compara las líneas `Windows audio` y `Audio master` con el formato compartido y el controlador elegido.
2. Cambia el volumen y el silencio de Windows. Verifica que se mantengan esos valores y que el juego no reconstruya la salida por ese motivo.
3. Cambia el dispositivo predeterminado mientras suenan un ambiente en bucle, diálogo y una cinemática. Repite con dos dispositivos del mismo formato. Comprueba que el audio no quede duplicado.
4. Desconecta la salida, deja el sistema sin dispositivo y conecta otra salida. Busca `Windows audio endpoint restored` y comprueba que los nuevos sonidos se reproduzcan.
5. Prueba dos salidas en pantalla dividida, cambia la predeterminada y confirma las asignaciones. Cierra durante un intento de reconexión y vuelve a abrir el juego.
