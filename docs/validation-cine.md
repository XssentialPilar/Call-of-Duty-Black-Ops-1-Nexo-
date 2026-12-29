# NEXO BO1 1.3.11 · Validación de Cine

Pruebas locales en Windows con los módulos de historia y multijugador de la misma compilación Win32. Los nombres de las capturas se refieren a la carpeta Capturas de la entrega. Los siete registros filtrados se pueden comprobar con tools/qa/validate_smaa.py. La salida del verificador coincidió en los registros completos y filtrados.

| Sesión | Prueba | Resultado |
| --- | --- | --- |
| 24196 y 1920 | Opciones de SP y MP | Player en Settings, Gamepad y Controller Layout en Controls. Una sola entrada por opción. Foco, apertura por ratón, navegación con eventos de mando, regreso, cancelar y aplicar ajustes. |
| 22100 | MP en Nuketown, cuatro vistas de 960 × 600 | Cuatro modos SMAA en cuatro cámaras. Cada nivel empezó en el mismo fotograma para todos los jugadores. |
| 25328 | Zombis en Kino der Toten, una vista de 1920 × 600 y dos de 960 × 600 | Cuatro modos SMAA en las tres cámaras. Se excluyó la introducción compartida. |
| 25208 y 13512 | Invitados de MP y Zombis con una vista de 1280 × 720 | Cuatro modos SMAA en cada cliente. |
| 24480 | MP con MSAA de hardware | Cuatro vistas de 640 × 400 sobre el destino compartido de 1280 × 800 con cuatro muestras. Comprobación del descriptor de Direct3D por vista y del estado final. |

La prueba de SMAA exige bordes, pesos y píxeles modificados. Exige la pareja espacial en S2x y 4x, y el uso del historial solo en T2x y 4x. Los giros de las siete cámaras de los anfitriones produjeron vectores y cambios de color con cero cambios de alfa y cero vectores inválidos en las lecturas comprobadas. Un encuadre inmóvil puede conservar la nitidez cuando gira otra cámara. En MSAA se comprobó el número de muestras de la superficie, sin una comparación de píxeles individuales por muestra.

Se corrigió un cierre en Kino al descartar luces detrás de la cámara. El registro de primitivas se inicia después del descarte geométrico. La escena, la partida y el cierre posterior pasaron en ambos procesos. El cambio de tamaño en la distribución de tres jugadores reutiliza las superficies temporales de cada tamaño. Las cámaras de misiles y los reflejos secundarios conservan el tratamiento del juego.

La partida por enlace se ensayó en dos procesos de esta misma PC con una invitación de prueba. Se verificó la sala en 1062 ms por ruta directa y se confirmó la entrada al lobby y a una partida con dos jugadores y tres bots enemigos en dificultad Hardened. Ambos procesos salieron con código 0. Es una prueba local de admisión. No mide la latencia por Internet ni el servicio itty.ws.

Las pruebas de CPU de x86 y x64 incluyeron 190 casos de selección de vista e historial y 720 del menú de AA por arquitectura, además de proyección, perfiles, preferencias, nombres, identificadores y sonidos de menú. Se verificó la reconstrucción de 3052 archivos de src a partir de la base fijada, los parches y las superposiciones. El instalador se ensayó en carpetas aisladas con 14 idiomas, 24 escenarios de instalación incompleta y 6 de recuperación del audio.

No se probaron todas las campañas, mapas, GPU, resoluciones, dispositivos de audio ni mandos físicos. Los eventos de prueba de mando se enviaron al sistema de entrada del juego. No se midió el ping entre dos redes de Internet. La compilación es local y no reemplaza la versión pública.
