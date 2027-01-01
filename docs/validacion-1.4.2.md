# NEXO BO1 1.4.2 · Validación local

La [actualización de red y Campaña](seguridad-online-s2.md) incluye pruebas locales del transporte, controles del anfitrión y lectura de los 14 expedientes de INTEL. Sigue pendiente probar esta revisión entre dos redes independientes.

Las pruebas de la edición inicial cubren la detección de los 20 mapas adicionales y partidas en tres mapas. Usamos una instalación de PC con voces originales en inglés, una copia de laboratorio, subtítulos y menús en español latino y cuatro mandos virtuales.

## Partidas en pantalla dividida

| Mapa | Prueba | Texturas precargadas | Pendientes al terminar la precarga | Referencias sin resolver |
| --- | --- | ---: | ---: | ---: |
| [Stadium](media/v142/stadium-four.png) | Retirar y recuperar un archivo compartido con la sala abierta | 1061 | 0 | 8 |
| [Luna](media/v142/moon-four.png) | Agregar el parche del mapa después de abrir la sala | 850 | 0 | 26 |
| Array | Entrar en un mapa base de Multijugador | 1151 | 0 | 8 |

En Stadium se creó un archivo parcial en `main` mientras la copia válida seguía en `main_shared`. La sala retiró Stadium y limpió el filtro de mapas. Al quitar el archivo parcial, Stadium volvió a la lista y la partida se inició. En Luna, el anfitrión pudo confirmar el mapa después de recuperar el parche en la carpeta de idioma. Las tres sesiones terminaron con un cierre normal. La prueba de Array se realizó antes de añadir la rutina de laboratorio para Stadium.

La cola de texturas y las referencias internas del motor miden cosas distintas. Quedaron ocho referencias a materiales, efectos y un arma tanto en Array como en Stadium. Las 26 de Luna coinciden con las tres ejecuciones anteriores de ese nivel. Se incluyen entre ellas efectos, materiales y una referencia de menú. No se ha comprobado el efecto visual de cada ausencia.

## Pruebas automatizadas

| Comprobación | Casos correctos |
| --- | ---: |
| [Bancos de voces en inglés](../tools/qa/validate_speech_live.py) | 61 |
| [Cambios en vivo, bloqueos temporales, idiomas y subtítulos](../tools/qa/validate_provider_live.py) | 73 |
| [Inventario de 12 mapas de Multijugador y 8 de Zombis](../tools/qa/validate_provider_live.py) | 56 |
| [Archivos IWD](../tools/qa/validate_iwd_live.py) | 22 |
| [Archivos de zona FF](../tools/qa/validate_content_ff.py) | 116 |
| [Verificador de niveles](../tools/qa/test_zone_checks.py) | 5 |

El inventario de los 20 mapas usa 44 archivos reales y simula el indicador de zonas localizadas del motor. Se retiró cada mapa por separado y se comprobó el efecto de quitar archivos compartidos de los cinco grupos de contenido. [Procedimientos de reproducción](validacion-dlc-zombis.md).

La prueba de voces utilizó los 15 archivos localizados de la edición inglesa. Los casos en francés y alemán usaron bancos sintéticos para comprobar el selector y las lecturas. La cobertura por grupos permite reconocer descargas incompletas habituales. No certifica cada diálogo de todas las ediciones. Sigue pendiente confirmar el resultado en el equipo del [informe original](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/issues/2).

## Instalador para Windows

En la actualización se comprobaron las huellas y los tamaños de 1284 recursos del instalador, los 14 catálogos de idioma y 24 casos de instalación incompleta. También se probaron la instalación selectiva, la reparación y la restauración en una carpeta aislada. El lanzador, los dos módulos de juego y la DLL de idiomas coinciden con los que se probaron en el entorno aislado. El instalador carece de firma Authenticode.

[Descarga de la versión 1.4.2](https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-/releases/tag/v1.4.2) · [Cómo verificar el archivo](install.md#verify-the-download) · [Guía en español](guia-1.4.2.md)
