# NEXO BO1 1.4.1 · Validación local

El cambio más visible en esta PC fue la reducción del tiempo entre cuadros en Radiation. Las pruebas también identificaron solicitudes de recursos de otros modos. Quedan referencias pendientes y falta recorrer el resto de los niveles en partida.

## Rendimiento medido en Radiation

Estas mediciones corresponden a las pruebas de desarrollo de 1.4.1 con una sonda temporal. Se retiró la sonda antes de generar el instalador.

| Medida | 1.4.0 | 1.4.1 |
|---|---:|---:|
| FPS de las tres pasadas | 132,36 / 146,16 / 118,44 | 156,32 / 156,80 / 149,87 |
| FPS conjuntos | 132,32 | 154,33 |
| Intervalos válidos | 9.924 | 11.572 |
| Tiempo medio por cuadro | 7,56 ms | 6,48 ms |
| Percentil 99 | 22,21 ms | 16,68 ms |
| FPS equivalentes del 1 % más lento | 24,96 | 29,35 |
| Cuadros de más de 25 ms | 74 | 58 |
| Cuadros de más de 50 ms | 20 | 16 |
| Pausa máxima | 144,56 ms | 122,27 ms |

La tasa conjunta aumentó **16,63 %**. Se dividió el número de intervalos por la suma de sus duraciones. El percentil 99 es el tiempo que el 99 % de los intervalos no supera. Persisten tirones.

Se usó la misma repetición en primera persona con movimiento, con inicio en el tiempo de servidor 293600 ms. Cada pasada descartó 10 s de calentamiento y tomó unos 25 s de juego. D3D9 en ventana de 1280 × 720, salida de 180 Hz y MSAA del dispositivo en 0. Se midieron intervalos de presentación del juego con QueryPerformanceCounter tras la espera de salida. Esta medida no verifica cuántos cuadros mostró físicamente el panel.

Las pruebas fueron consecutivas en la misma PC, con cachés y actividad de fondo variables. La primera serie de 1.4.1 sin el último ajuste de sincronización dio 138,06 FPS. El cambio final evita repetir una espera de refresco ya cumplida en el monitor seleccionado. Conserva el control de ritmo en menús, cargas y topes distintos del refresco. Las cifras no se extrapolan a otros mapas, equipos, resoluciones ni a cuatro cámaras simultáneas.

## Qué se corrigió

- La consulta de recursos opcionales distingue entradas reales de marcadores vacíos. Si la base aún carga la zona, mantiene la ruta de espera normal. Se conservaron los avisos de recursos obligatorios.
- Las torretas usan primero el nombre exacto. En MP se comprueba la variante con sufijo de modo antes de registrarla. También se revisaron las combinaciones generadas de accesorios, la tabla de cuadrícula, los menús y los scripts opcionales.
- Se corrigieron registros de efectos, referencias de modelos destructibles, carga de animaciones opcionales, reasignación de modelos al reanudar y recursos del cielo. Los árboles compartidos conservan los nombres de las hojas ausentes y generan un resumen por árbol. El uso efectivo de una animación ausente sigue generando un aviso individual.
- La visibilidad respeta los límites de los grupos de superficies, la escala de cada modelo y el estado de sombras por superficie. El ordenamiento comprueba si la lista ya está ordenada. En el microensayo de 8.192 claves ordenadas pasó de 129,30 a 12,40 µs. Con 8.192 claves agrupadas por materiales empeoró de 561,85 a 634,10 µs en esa ejecución.
- Campaña y Zombis esperan la zona del menú para cargar su lista completa, solicitan los créditos al dibujarlos y solo activan la visión submarina predeterminada cuando está disponible. El texto de créditos se normaliza dentro del búfer y las tablas incompletas dejan de consultarse en cada cuadro.

## Comprobaciones dentro del juego

| Escena | Referencias 1.4.0 | Referencias 1.4.1 | Texturas prioritarias listas | Carga de zona 1.4.0 → 1.4.1 |
|---|---:|---:|---:|---:|
| Nuketown | 75 | 15 | 12/12 | 2666 → 2650 ms |
| Radiation | 58 | 9 | 16/16 | 3586 → 3472 ms |
| Kino der Toten | 892 | 90 | 12/12 | 5563 → 5494 ms |
| Cuba | 1868 | 83 | 12/12 | 9138 → 9410 ms |

Cada referencia es un par de tipo y nombre distinto en los avisos «Could not load» entre la carga localizada y la descarga del nivel. La caída del conteo incluye consultas opcionales evitadas y avisos agrupados de animaciones. Contar avisos no permite calcular cuántos recursos se recuperaron. La duración de carga corresponde al fastfile principal, una observación por escena, sin garantía de reducción. Las texturas prioritarias se miden en la primera vista. El resto sigue el presupuesto de streaming.

- Multijugador rotó de Nuketown a Radiation con cuatro jugadores locales y cuatro espacios de bots. El verificador confirmó dos cierres de zona. No evaluó todas las trayectorias de vehículos.
- Kino der Toten llegó a los resultados de cuatro jugadores, descargó y volvió a cargar el mapa. El recorrido fue más largo que el de referencia. La segunda carga registró 72 referencias y 12 de 12 texturas prioritarias.
- Cuba entró en partida, se pausó, se reanudó y cerró normalmente.
- El verificador de archivos revisó los 158 fastfiles instalados, 86 comunes y 72 en inglés. Contrastó cabecera, descompresión completa, longitudes y estructura básica de 100.294 entradas declaradas. No detectó archivos dañados con esos criterios. Una coincidencia de texto dentro de un archivo no demuestra que el motor haya enlazado ese recurso.
- Siguen apareciendo referencias como `python_speed_snub_mp`, `explosions/fx_exp_tanker`, `AGM_114` y materiales del HUD. La tabla de créditos aparece en frontend y outro. La visión submarina predeterminada aparece en creek_1 y zombie_temple. No se copiaron archivos de otras versiones del juego.

## Reproducción y controles

1. Preparar árboles de pruebas independientes de ambas versiones. Para medir, aplicar `tools/qa/mp_fps_probe.patch` en la raíz del motor expandido, compilar MP x86 y volver a vincular el lanzador de prueba. La sonda solo se usa en copias aisladas.
2. Con el mismo perfil de prueba y la misma repetición local de Radiation, activar `BO1_N4_QA=1`, `NEXO_QA_POV` con el nombre de la repetición sin extensión y `NEXO_QA_BENCH=1` en el flujo de reproducción de MP. Repetir tres veces por versión. Conservar los CSV individuales.
3. Desde la carpeta de mediciones, usar `python <repo>/tools/qa/compare_pov_frames.py --before before0.csv before1.csv before2.csv --after candidate0.csv candidate1.csv candidate2.csv`. El análisis rechaza intervalos inválidos, archivos repetidos e inicios o resoluciones incompatibles.
4. Validar las zonas con `audit_installed_zones.py` y las sesiones con `validate_zone_run.py`. Para el reinicio de Zombis, pasar `sp zombie_theater zombie_theater --prefix en --zombie-restart`. El control requiere al jugador vivo, resultados y un reinicio confirmado.
5. Las pruebas x86 cubrieron resolución de recursos, precarga, lotes de streaming, orden de dibujo, visibilidad, modelos, animaciones, efectos y créditos. También se probaron estadísticas de MP y conexión LAN entre procesos locales. Queda pendiente probar dos equipos en redes diferentes.

## Comprobaciones de publicación

- Se corrigió un fallo de iluminación de modelos estáticos al cargar una vista invitada. La caché se inicializa al cargar el mapa y se comprueba a qué modelo pertenece cada entrada antes de usarla o liberarla. En dos sesiones de Nuketown y una de Kino der Toten con cuatro jugadores locales no se reprodujo el cierre.
- Se revisaron el menú Jugador, los controles, la selección de idioma, la tarjeta de jugador, el historial de combate, los bots y las opciones gráficas. Tras corregir las ayudas de «Crear partida» y «Unirse por enlace», se verificaron ambas en Multijugador con textos en español latino y voces en inglés. Las [capturas](gallery.md) muestran las pantallas revisadas. Las pruebas de invitaciones en esta PC no cubren una conexión entre dos redes domésticas.
- Se reprodujo la aplicación de los parches del motor desde la base original para los 66 archivos de los 34 parches más recientes. Coincidieron con el árbol usado para compilar.

## Paquete

El instalador Nexo-BO1-1.4.1-AudioNativo.exe usa el audio nativo del juego. Contiene 1.235 archivos y no incluye el procesador externo de audio espacial. Se validaron los 14 idiomas de la interfaz del instalador, la selección de paquetes y la coexistencia de español latino y español de España. Pasaron las 24 pruebas de instalación incompleta, la comprobación de dependencias y las pruebas de restauración en una copia aislada.

Microsoft Defender no informó amenazas durante el análisis local de este paquete. El instalador carece de firma digital. [Comprueba la descarga](install.md#verify-the-download) antes de ejecutarlo. Para jugar en red, instala 1.4.1 en cada PC y crea una invitación nueva.

SHA-256 del instalador

`3bf83772f15b6f579f9b775b9e5eef2a39e5905425b4c1e8e8342b85bf56e5a5`
