# NEXO BO1 1.3.12 · Audio y guía de prueba

## Jugar con los ajustes de Windows

1. Cierra el juego y abre `Nexo-BO1-1.3.12.exe`. Selecciona la carpeta de Black Ops para PC que contiene los datos originales. El instalador comprueba los recursos locales y el reproductor de video. Si faltan archivos, repara la copia antes de volver a intentarlo.
2. Abre el ejecutable de NEXO que corresponde a la instalación. En Steam se conserva el ejecutable original y se utiliza `NexoBO1.exe`. Cambia entre Campaña, Zombis y Multijugador desde el juego. El motor x86 recibe las voces individuales dentro de los módulos de siempre. La instalación incluye las dependencias privadas.
3. Para jugar con el dispositivo predeterminado, deja la configuración tal como está. Con una o dos salidas se conserva la mezcla habitual. Con más canales se usa la geometría detectada cuando es compatible. En el modo automático, NEXO sigue el dispositivo predeterminado de Windows. Si cambias de modo de proceso, reinicia el juego.

El instalador deja una plantilla en `NexoBO1\config\bo1_spatial_master.example.ini`. Para personalizarla, copia ese archivo a `bo1_spatial_master.ini` en la misma carpeta. Conserva la sección `[audio]`. En rutas con caracteres internacionales usa UTF-16 LE con BOM. Para recuperar el modo automático, cierra el juego y cambia el nombre de tu INI personal. Al restaurar el juego se conservan los archivos personales. Mantén los ejemplos originales sin cambios y guarda tus diseños con otro nombre.

## Perfil de escucha

En Sonido elige el equipo y el nivel de escucha. El juego combina `snd_menu_speaker_setup` (0 para TV, 1 para sonido envolvente y 2 para audífonos) con `snd_menu_listen_level` (0 para QUIET y 1 para LOUD). Una selección explícita en `snd_master_override` tiene prioridad.

La reproducción por altavoces y la binaural conservan la ecualización y la dinámica del perfil original. NEXO no añade un refuerzo fijo de 4.5 dB ni otro limitador al final. Ajusta el volumen del juego y de Windows según tu equipo. El indicador de pico del panel solo avisa. Si la señal alcanza 0 dBFS, baja el nivel de la mezcla o la ganancia de las salidas.

El grabador RF64 toma la mezcla antes del procesamiento maestro. La calibración, los coeficientes HOA sin decodificar y las pistas de objetos dedicadas también quedan fuera de este procesamiento.

## Elegir la salida

En `mode=embedded_x86` el procesamiento corre en el juego, hasta 16 canales, con la cantidad de salidas que realmente entregue el dispositivo y un máximo de orden 4 para la decodificación. Usa `backend=XAudio2_Native`. Un preset manual debe coincidir con los canales disponibles. Para 16 canales también se puede usar el puente.

En `mode=daemon_x64` el juego abre y cierra el proceso auxiliar automáticamente. Elige un nombre concreto de [la tabla de distribuciones](PRESETS.md). El cambio de salida dentro de este modo se detecta al guardar el INI. Durante la apertura de un dispositivo o si falla, el juego conserva una ruta de audio propia. El lanzador verifica los tres componentes opcionales antes de permitir el puente. Si falta uno, reinstala la misma compilación completa con su instalador.

| Valor de backend en x64 | Equipo y ajuste |
| --- | --- |
| XAudio2_Native | Para un dispositivo compatible de hasta ocho canales, por ejemplo `layout=5.1`. |
| WASAPI_Exclusive | Usa el ID de endpoint en `device_name`. El controlador tiene que aceptar los canales solicitados a 48 kHz. Elige un dispositivo libre, distinto al que ocupa el juego si hay conflicto. |
| ASIO_64bit | Escribe en `device_name` el nombre exacto del controlador ASIO de 64 bits instalado. En el panel del fabricante ajusta 48 kHz. Para Dante o MADI comprueba el reloj y conecta cada salida a su destino físico. |
| Windows_SpatialAudio_Objects | Activa el sonido espacial en Windows y selecciona `layout=7.1`. La cama y la cantidad de objetos dependen del endpoint. |
| ADM_OSC_ObjectStream | Usa la interfaz ASIO anterior y define `adm_osc_host_port` con una IP y puerto del receptor, por ejemplo `127.0.0.1:9000`. Enruta los primeros ocho canales como cama 7.1 y los siguientes como objetos, hasta 120. El PCM lleva la ganancia aplicada. [ADM-OSC](https://immersive-audio-live.github.io/ADM-OSC/) lleva los metadatos por UDP sin cifrar. Usa una red de confianza. |
| Binaural_SOFA_Virtualizer | Para audífonos, indica tu propio archivo SOFA compatible en `hrtf_sofa_path` con ruta absoluta. Usa por ejemplo `layout=22.2_ITU_SystemH`. Admite hasta 64 altavoces virtuales con salida estéreo. Incluye [libmysofa](https://github.com/hoene/libmysofa/releases/tag/v1.3.5). Las mediciones las elige el usuario. |
| RF64_Multichannel_Recorder | Para diagnóstico. Escribe entre 1 y 128 pistas de 32 bits flotantes a 48 kHz y mantiene la reproducción habitual. |

## Ejemplo de grabación

Crea primero la carpeta de destino en una unidad local con espacio libre. La variable `{id}` distingue los procesos. Usa una ruta nueva para cada sesión.

```ini
[audio]
mode=daemon_x64
backend=RF64_Multichannel_Recorder
layout=22.2_ITU_SystemH
spatializer=vbap3d
buffer_frames=256
record_path=C:\PruebasNexo\orbita-{id}.wav
write_stats=1
diagnostics=1
```

A 64 canales se generan unos 737 MB por minuto y a 128 unos 1.47 GB por minuto, por proceso. El grabador vigila una reserva de 1 GiB más la cola pendiente y cierra la grabación si el margen falta o no se puede consultar. Revisa los contadores en el archivo `.wav.txt` al cerrar. Para dejar de grabar vuelve al modo automático. El diagnóstico puede contener sonidos privados del juego.

## Calibración y mezcla

Con `diagnostics=1` en x64, enfoca la ventana de diagnóstico. F9 cambia el tamaño del panel. En la salida de altavoces, empieza con volumen bajo. 1 recorre las salidas con ruido rosa, 2 genera la órbita y 3 comprueba los graves. Esc o 0 detiene la prueba. Comprueba cada canal físico de forma independiente.

- Usa `layout=custom_layouts/22_2.json` como punto de partida para una sala propia. Hay ejemplos de 24, 35, 64 y 128 salidas. Para remapear, `channel_remap` recibe una lista de pines separados por comas desde 1, sin repetir. En JSON se ajustan también `trim_db` y `delay_ms`.
- Para altavoces elige `spatializer=vbap3d`, `allrad_hoa` o `dbap`. Para el perímetro físico elige `wfs`. El orden HOA va de 1 a 7. Para exportar los coeficientes ACN/SN3D elige por ejemplo `layout=7OA_64ch`. No envíes los coeficientes directamente a altavoces sin decodificar.
- `buffer_frames` acepta 64, 128, 256 o 512. El bloque de salida y el tiempo del grafo de XAudio2 son independientes. Los medidores internos no miden la latencia acústica.
- `lfe_mode` acepta native, mono, dual_mono, stereo, corners y front_rear. Ajusta `lfe_crossover_hz` de 60 a 120 y `lfe_gain_db` de 0 a 10. La opción de ocho graves establece la distribución. La alineación de la sala requiere mediciones.
- `ui_2d_bus` admite FL_FR y FL_FC_FR. Mantén `elevation_scale=1` para respetar los ángulos del motor. Las fuentes sin posición que permiten recuperar dirección horizontal se identifican como Matrix Fallback.

## Alcance técnico

La integración utiliza el código de los motores compatibles. Obtiene la posición de la voz y los ejes del oyente antes de la mezcla y captura PCM por voz ya procesado por XAudio2. La conversión de posición usa 0.0254 m por pulgada, frente a 0° e izquierda a +90°. El acceso por código evita depender de firmas del ejecutable o de una DLL que suplante al sistema. La tabla de transporte admite 256 voces. La integración de este motor reserva 148 posiciones. El puente procesa la señal directa y no reproduce por separado toda la reverberación de los buses originales ni el audio del reproductor de video.

La ruta de altavoces usa rampas, cruce LR4 y la mezcla del perfil seleccionado. AllRAD emplea cuadratura de Gauss y muestreo azimutal. WFS es un modelo perimetral de prueba. Las ubicaciones se documentan como referencias, incluida [ITU-R BS.2051-3](https://www.itu.int/dms_pubrec/itu-r/rec/bs/R-REC-BS.2051-3-202205-I%21%21PDF-E.pdf). Los nombres comerciales identifican geometrías o aproximaciones. La salida depende de la interfaz, su controlador y su capacidad efectiva. No se ofrece certificación de formatos propietarios.

## Compilar desde el código

En Windows x64 usa MSVC con herramientas Win32 y x64, SDK de Windows, DirectX de junio de 2010, Git, CMake y Python con pefile. Consulta `docs/build.md` en el proyecto para las dependencias del instalador. En PowerShell desde la raíz del código, con una carpeta de salida vacía y corta, ejecuta lo siguiente.

```powershell
python .\tools\build.py C:\NexoBuild --verify-symbols
python .\tools\package.py C:\NexoBuild C:\NexoDeps
python .\tools\qa\validate_images.py C:\NexoBuild\package\Payload
```

El flujo compila los motores x86 y los componentes privados, y al final vincula sus huellas al lanzador. Para pruebas independientes, desde `C:\NexoBuild\engine\src\spatial24` con Visual Studio 2026 usa lo siguiente.

```powershell
cmake --preset x86-hook
cmake --build --preset x86-hook
cmake --preset x64-daemon
cmake --build --preset x64-daemon
ctest --test-dir out/x86-hook -C Release --output-on-failure
ctest --test-dir out/x64-daemon -C Release --output-on-failure
```

Para distribuir cambios reconstruye también el lanzador y el paquete. El instalador es la unidad de despliegue.
