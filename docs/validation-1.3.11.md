# NEXO BO1 1.3.11 · Compilación local de prueba

Usa el instalador completo de esta carpeta. Cierra el juego, elige la instalación de Black Ops para Windows y comprueba la ruta antes de confirmar. No necesitas copiar DLL ni iniciar un programa de audio. Conserva el instalador para restaurar esta misma versión. Si tienes otra copia instalada en otra ruta, selecciónala y verifica su destino de forma independiente.

## Instalación

**Seleccionar ejecutable** y **Ctrl+O** abren el diálogo del sistema. Puedes pegar la ruta a BlackOps.exe. Cancelar conserva la selección anterior. La búsqueda inicial revisa instalaciones conocidas y bibliotecas registradas. Usa **Buscar en discos** para un recorrido completo. En Steam el lanzador es NexoBO1.exe y los originales se conservan. En las otras instalaciones compatibles se respalda y actualiza el ejecutable seleccionado. Evita elegir el servidor o el ejecutable de multijugador.

La interfaz usa [OpenFileDialog de Microsoft](https://learn.microsoft.com/en-us/dotnet/api/system.windows.forms.filedialog.autoupgradeenabled?view=netframework-4.8.1). La carpeta se abre con los controles y el idioma del sistema. Los mensajes propios de NEXO usan el idioma seleccionado. Para el audio avanzado consulta [AUDIO.md](../engine/overlay/src/spatial24/AUDIO.md) y [PRESETS.md](../engine/overlay/src/spatial24/PRESETS.md).

| Entorno | Alcance comprobado |
| --- | --- |
| Windows 11 x64 | Compilación, apertura y cancelación de los dos estilos de diálogo nativo con la ventana del programa de pruebas, instalación y restauración en carpetas de ensayo. |
| XP SP3 y Vista SP1 o posterior con .NET 4 | Objetivo de compatibilidad para la selección y el diagnóstico. Se compilaron las referencias x86 de .NET Framework 4 Client Profile. Prueba simulada de los requisitos del motor. La instalación del juego queda bloqueada en estos sistemas. |
| Windows 7 SP1, 8, 8.1 y 10 | Se probó la lógica de versiones y funciones ausentes mediante simulación. Requiere las bibliotecas de Windows, el cargador actualizado y los recursos correspondientes del juego. |

Los [requisitos de .NET 4](https://www.microsoft.com/en-us/download/details.aspx?id=24872) y los del motor son distintos. El lanzador exige [funciones de carga segura de DLL](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-adddlldirectory). Se recomienda Windows 11 x64. No se ha ejecutado esta compilación en XP, Vista, 7, 8, 8.1 ni 10. La prueba de interfaz proyecta seis escalas en 14 idiomas. Los 70 cuadros capturados corresponden al equipo de prueba.

## Resultados

- Instalador de 44 archivos de juego. Pasaron la detección de bibliotecas secundarias, comprobación de Bink, restauración de originales de Steam, nombre personalizado, nombres Unicode, bloqueo por archivo ocupado, recuperación de una copia interrumpida, reinstalación sin duplicar y conservación de partidas y JSON personales. No se instaló esta versión en las copias principales.
- El lanzador verifica nueve imágenes privadas. Pasaron 24 pruebas de instalación incompleta del núcleo y seis de componentes de audio dañados o ausentes. Los motores cargan el audio nativo si no se puede usar el puente opcional.
- Se corrigió la lectura incompleta de las estadísticas del arma que provocaba una infracción de acceso. Se protegieron las gráficas al faltar muestras. Combat Record pasó por 22 vistas, el arma favorita, Playercard y clases. La captura de 1280 × 720 muestra cinco pestañas despejadas.
- Una partida de prueba de Multijugador con dos clientes locales y tres bots completó verificación, lobby, partida y salida de ambos procesos. La verificación tomó 1266 ms en esta sesión. Es una medición local.
- Se reconstruyó el árbol del motor con los parches y se cotejaron 3028 archivos. Pasaron las dos pruebas rápidas x86 y las ocho x64. En 128 presets y 1 424 896 evaluaciones de ganancias, el error máximo de energía fue 0.000006053. El error de ortogonalidad HOA fue 0.0000000523. El cruce LR4 pasó a 60, 80 y 120 Hz. Se verificó el orden lógico de pines de 22.2, 15.1.8, 16.2.6, 64 y 128 canales con buffers sintéticos.
- Prueba IPC de 60 s con 128 voces mono a 48 kHz. Se recibieron 11 250 de 11 250 paquetes. Cero llamadas detectadas a C++ new en la zona medida, desbordamientos, paquetes corruptos o plazos incumplidos. Mediana 0.0409 ms, percentil 99 de 0.1863 ms y máximo 0.7375 ms. Se midió el transporte entre vistas de memoria, sin incluir XAudio2, la salida física ni los controladores.
- Prueba independiente del puente x86 a x64 con 128 voces, 200 bloques, 48 000 fotogramas y 64 pistas RF64. Se comprobó el retorno a la mezcla nativa tras cerrar el proceso auxiliar. Se probó la respuesta izquierda y derecha de una medición SOFA local.
- Prueba de juego con grabación de diagnóstico silenciada. Los procesos registraron 5 005 440 y 5 631 840 fotogramas estéreo, con posiciones nativas y recuperaciones de matriz identificadas por separado. Los dos informes indicaron cero fotogramas perdidos. Los archivos RF64 distribuidos de 24 y 64 canales contienen una señal sintética independiente.

La validación con dispositivos ASIO, Dante, MADI, receptores de objetos, salidas físicas de 24 a 128 canales y otras ediciones de Windows sigue pendiente. La disponibilidad de una distribución lógica depende de las capacidades del dispositivo y del contenido de la copia. Los ejemplos de audio no incluyen contenido del juego.
