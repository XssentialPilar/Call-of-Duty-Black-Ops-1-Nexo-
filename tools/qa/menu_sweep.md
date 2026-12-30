# Prueba de cambio de idioma en los menús de BO1

Esta prueba se ejecuta en una copia de pruebas de NEXO. No se ejecuta en la instalación del jugador. Cambia el idioma de interfaz mediante el mismo controlador de la página Jugador. No ordena unirse a una partida, abrir un archivo compartido ni iniciar una partida.

1. Compila los dos módulos, los paquetes, la DLL de idiomas y el anfitrión correspondiente. Prepara un entorno de pruebas con datos del juego, todos los paquetes de NEXO, una copia independiente de localization.txt y un perfil temporal. Nunca uses un enlace físico para archivos de configuración o guardado.
2. En esa copia, usa el nombre de prueba NexoCheck.exe y crea el marcador nexo-isolated-menu-test.flag. Asigna LOCALAPPDATA al directorio de pruebas. Usa BO1_N4_QA=1, BO1_MENU_TRACE=menu-languages, NEXO_QA_MENU_CATALOG=1, NEXO_QA_MENU_BOUNDS=1 y NEXO_QA_PROBE_SUBS=1 solo para ese proceso.
3. Ejecuta una vez con NEXO_QA_43=1, otra sin indicadores de resolución y otra con NEXO_QA_FULLHD=1. No actives los dos indicadores a la vez. Usa el tamaño que Direct3D registró en cada arranque. Comprueba que los registros puente-sp.log y puente-mp.log incluyan la marca de finalización de cada recorrido. Si hubo varios intentos, conserva todos los registros e identifica por separado el proceso que terminó.
4. Pasa las parejas de identificadores SP y MP al verificador. Usa cada pareja solo una vez por resolución.

    python -B tools/qa/validate_menu_sweep.py RUTA_PRUEBA RUTA_INFORME --run PID_SP1 PID_MP1 --run PID_SP2 PID_MP2 --run PID_SP3 PID_MP3 --strict

## Prueba de diálogo en el área segura

El indicador NEXO_QA_PROBE_SUBS solicita en la copia de prueba una frase de Zombis en dos líneas durante la calibración. Este diálogo no pertenece a esa escena. En puente-sp.log comprueba las marcas Probe dialogue de cada idioma y contrasta las capturas de first_time_safe_area_adjust con las posiciones de Continuar y los ajustes de ancho y alto. El canal de mensajes del menú y los subtítulos del reproductor de video tienen rutas de dibujo independientes.

## Controles de confirmación y registros

En modo estricto se exige el paso por la ventana de diálogo para los 13 idiomas y dos marcas Probe action por idioma en Multijugador. Se comprueba que las dos filas tengan la misma columna y escala, y dejen margen. Al repetir una campaña de pruebas, usa una carpeta de resultados limpia. Windows puede volver a asignar el mismo identificador de proceso. El motor no sobrescribe los catálogos language-PID-ID.tsv de otro ensayo. Conserva los registros y capturas asociados a cada informe.

## Interpretación

La tabla Matriz.csv conserva por separado las definiciones de cada motor. Las 30 pantallas tienen 35 definiciones porque cinco se comparten. Una llamada al motor que devuelve falso se registra en la columna Dibujado con valor 0. El valor 1 no implica que hubiera texto. La columna Textos observados cuenta llamadas al pintado de texto que atravesaron el punto de medición, no todos los textos de controles personalizados. Las ayudas del visor se prueban por separado cuando aún no hay una captura cargada.

El informe Resumen.json incluye el catálogo completo registrado por ambos motores. Las medidas de filas simples, las ramas posibles de expresiones y los rótulos anclados se calculan por separado. Las cajas de 0 o 1 unidad son anclas y no definen el ancho disponible. Se comprueba su texto con la fuente de BO1 y un margen de referencia en el lienzo de 640 por 480. Para el visor se reservan 12 unidades entre los inicios de las ayudas, separados por 200 unidades. El verificador identifica tanto errores de correspondencia con el paquete como cambios de tamaño excesivos. No mezcla los controles de gráficos aún sin inicializar en el menú de MP con los que ya estaban registrados en Campaña.

Revisar.json agrupa las excepciones por idioma y resolución. El análisis no ejecuta expresiones de red ni rellena marcadores con datos de jugadores. Un informe sin incidencias no certifica contenido generado durante una partida, datos de terceros, todos los tamaños posibles ni la calidad lingüística de las demás escenas.
