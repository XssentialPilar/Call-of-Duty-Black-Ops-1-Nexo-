# NEXO BO1 1.4.1 · Carga de niveles y Direct3D 9

Pruebas locales en Windows con la RTX 5050 Laptop GPU. Las compilaciones comparadas corresponden a revisiones internas de la 1.4.1. Se usó una copia aislada con perfiles de prueba.

## Pantalla dividida

Cuatro cámaras locales con mandos simulados. Nuketown incluyó cuatro espacios de bots. Cada serie reúne dos partidas por mapa en ventana de 1280 × 720 con VSync a 180 Hz, AA nativo en 1 y MSAA del dispositivo en 0. Cada muestra cubre unos 19 segundos de juego.

| Mapa | FPS anteriores | FPS actuales | Cambio | Cuadros >50 ms antes → ahora | Subidas de texturas antes → ahora |
|---|---:|---:|---:|---:|---:|
| Nuketown | 46,70 | 52,84 | 13,1 % | 8 → 0 | 1170 → 191 |
| Kino der Toten | 34,99 | 42,81 | 22,4 % | 4 → 2 | 975 → 60 |

Se dividieron las presentaciones por la duración total reconstruida a partir de las tasas redondeadas. El conteo de subidas corresponde al contador D3D9 durante la sesión activa. Los cuadros largos corresponden a la ventana de medición. El percentil 99 indica el tiempo que no supera el 99 % de los intervalos del hilo principal. Los FPS se basan en presentaciones, sin medir el panel físico.

| Mapa y serie | FPS por pasada | P99 en ms | Máximo en ms | Inicialización del cliente en s |
|---|---:|---:|---:|---:|
| Nuketown · anterior | 42,11 / 51,29 | 48,04 / 26,81 | 115,19 / 83,27 | 2,24 / 2,21 |
| Nuketown · actual | 50,99 / 54,69 | 37,69 / 23,52 | 45,29 / 34,30 | 4,96 / 5,19 |
| Kino der Toten · anterior | 31,51 / 38,49 | 43,69 / 47,12 | 77,33 / 93,21 | 1,93 / 2,10 |
| Kino der Toten · actual | 42,29 / 43,33 | 37,35 / 31,73 | 114,61 / 51,10 | 5,74 / 5,64 |

Las escenas con bots varían. Se repitió una muestra de control de Zombis porque coincidió con una compilación. La traza excluida se conserva en el JSON. Una variante intermedia con techo de 256 MiB produjo 56,23 y 42,04 FPS. También se conservan sus pasadas para evitar atribuir los cambios al límite de memoria por sí solo. La segunda pasada de cada mapa usa los binarios verificados contra el instalador. La primera usa el motor anterior al ajuste del plazo para niveles grandes. Las dos completaron la carga antes del plazo original.

## Radiation individual

Tres pasadas por serie con la misma grabación, inicio en 293600 ms del servidor, 10 s de calentamiento y unos 25 s de captura. Se utilizó el contador de alta resolución de Windows en los eventos de presentación. La instrumentación para medir la repetición se retiró antes del empaquetado.

| Serie | FPS por pasada | FPS conjuntos | P99 en ms | FPS del 1 % más lento | Cuadros >50 ms |
|---|---:|---:|---:|---:|---:|
| Anterior | 156,32 / 156,80 / 149,87 | 154,33 | 16,68 | 29,35 | 16 |
| Actual | 146,07 / 156,52 / 155,25 | 152,61 | 16,72 | 28,75 | 16 |

La compilación intermedia previa a los cambios del controlador de renderizado registró 151,27 FPS. Frente al punto de partida, la diferencia conjunta fue de -1,1 %. Tres pasadas permiten ver la variación entre ejecuciones. No bastan para asegurar que el cambio se repetirá en otra PC o escena.

## Qué se carga

El motor recorre las superficies, los materiales de los modelos estáticos en todos sus niveles de detalle, las imágenes vinculadas directamente al archivo de la zona y el historial local de uso. Una sola cola atiende a las cuatro cámaras. Para marcar una textura como lista se comprueba su identidad, el tamaño, el estado de lectura y la textura de GPU con el nivel de detalle solicitado. La medición se repite al llegar la primera vista.

| Escena | Listas / candidatas | Datos previstos en MiB | Margen autorizado en MiB | Espera de precarga en s | Avisos distintos |
|---|---:|---:|---:|---:|---:|
| Nuketown | 799/799 | 258,7 | 651,4 / 666,9 | 2,976 / 3,021 | 8 |
| Kino der Toten | 938/938 | 234,5 | 764,2 / 826,3 | 3,706 / 3,646 | 33 |
| Cuba | 1730/1730 | 480,6 | 811,4 | 6,563 | 39 |
| Radiation | 1052/1052 | 267,1 | 525,8 / 588,9 / 767,6 | 4,132 / 3,993 / 4,041 | Sin recuento comparable |

Las columnas muestran una sola cifra cuando todas las pasadas coinciden. La espera forma parte de la inicialización del cliente. En Kino bajó la frecuencia de los cuadros lentos, aunque el peor intervalo individual aumentó de 93,21 a 114,61 ms.

Los 256 MiB iniciales eran una regla de NEXO para decidir cuánto adelantar durante la carga. El máximo nuevo es 1 GiB (1.024 MiB) por mundo, compartido entre las vistas. Los módulos de Campaña/Zombis y Multijugador usan el mismo cálculo. Se descuentan las texturas existentes y se preserva un margen para asignaciones pendientes. Antes de ampliar el presupuesto se consideran el espacio virtual libre, la RAM, la memoria que el proceso todavía puede comprometer y la disponibilidad gráfica. No se aparta el máximo por adelantado.

El ejecutable x86 tiene LARGE_ADDRESS_AWARE. En Windows de 64 bits dispone de hasta 4 GiB de espacio virtual para todo el proceso, según los [límites de Windows](https://learn.microsoft.com/en-us/windows/win32/memory/memory-limits-for-windows-releases). El [presupuesto DXGI](https://learn.microsoft.com/en-us/windows/win32/api/dxgi1_4/ns-dxgi1_4-dxgi_query_video_memory_info) varía mientras se juega. Se comprobó el techo de 1 GiB simulando 4.128 imágenes de 256 KiB. La cola seleccionó exactamente 4.096 y dejó las otras 32 para más tarde. Los mapas de la tabla usan cantidades menores.

Se admiten hasta 4.096 candidatas por carga y 8 MiB por imagen prioritaria. Una espera normal se limita a entre 6,5 y 12 segundos según la carga inicial. La opción de espera larga permite entre 10 y 16 segundos. La espera termina al completar el trabajo o por cancelación, presión de memoria o 650 ms sin progreso. El resto continúa por la ruta progresiva del juego. En la primera prueba de Cuba, la espera fija de 6,5 s terminó con 123 pendientes. Eso motivó el ajuste del plazo.

Se verificaron la estructura y descompresión de 158 archivos de zona y los encabezados, tamaños y CRC de 21.583 imágenes en 57 contenedores IWD. Los avisos son pares distintos de tipo y nombre solicitados por el motor entre la carga y la descarga del mapa. Se conservan en el JSON. Por ejemplo, Nuketown solicitó «explosions/fx_exp_tanker». Verificar la integridad de los archivos disponibles no demuestra que cada referencia exista. Las cifras de precarga cubren las texturas candidatas, no todos los sonidos, efectos, objetos o eventos futuros.

## Direct3D 9 y estabilidad

En el proceso de prueba se observaron la biblioteca de Direct3D 9 de Windows y el controlador de NVIDIA. Los registros consecutivos se envían en bloques locales al pase, sin saltarse huecos ni reutilizar datos entre cámaras. [SetPixelShaderConstantF](https://learn.microsoft.com/en-us/windows/win32/api/d3d9/nf-d3d9-idirect3ddevice9-setpixelshaderconstantf) admite varias filas por llamada.

- En la prueba del dispositivo real, tres bloques de cuatro registros requirieron 3 llamadas en lugar de 12. La mediana de CPU de 11 series de 20.000 envíos pasó de 0,4636 a 0,1996 µs por grupo. Esta prueba mide el envío de constantes. No mide el tiempo de ejecución del shader en la GPU.
- Pasaron 50.000 secuencias de registros y 60.000 casos de materiales, incluidos valores repetidos, huecos, tablas incompletas y límites.
- Se evita bloquear y descartar el búfer de animación vacío. SMAA ahorra tres llamadas por muestra. Filmic ahorra entre 26 y 28 por secuencia evaluada. Se comprobaron 304 paquetes de constantes y 234 fallos simulados de estado o dibujo.
- El remuestreo de HUD reutiliza cuatro filas. Para el atlas de 512 × 1024, la memoria temporal de los vectores bajó de 16 MiB a 96 KiB. Se compararon 6.684.402 píxeles en 227 casos, con igualdad byte por byte.
- Se corrigieron los límites en la visibilidad de cada cámara y se verificaron 33.280 cajas y 65.536 pares de modelos y superficies. La cola superó 10.240 configuraciones y ocho fallos de lectura. Un error parcial ya no deja un puntero liberado pendiente de otro descarte.
- El guardado periódico utiliza una copia de los datos. Se probaron el reintento al pausar, el cierre, el cambio de modo y una lectura fallida después de publicar los datos sin acreditar dos veces los puntos.

## Alcance

Las pruebas dentro del juego cubren las cuatro escenas indicadas. No incluyen partidas por Internet, todos los DLC, todas las tarjetas gráficas ni todas las condiciones de pérdida del dispositivo. Quedan avisos de recursos y cuadros lentos.

El instalador utilizado en estas mediciones pertenecía a una revisión interna de 1.4.1. Consulta las [pruebas con audio nativo](validacion-1.4.1-perfil.md) y el [SHA-256 de la descarga publicada](release-1.4.1.md#before-updating).
