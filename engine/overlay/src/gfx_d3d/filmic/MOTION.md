# Desenfoque cinematográfico de NEXO

En **Settings → Graphics → Motion Blur** o **Opciones → Gráficos → Desenfoque**, elige desactivado, bajo, medio o alto. Al activarlo aparece el control de intensidad en la fila siguiente. Prueba primero calidad media, intensidad 100 % y obturador de 180°. F11 alterna el efecto durante una partida y en Opciones gráficas si la tecla está libre. El juego respeta las asignaciones de teclas y la escritura en consola o chat. Baja la intensidad si los giros dificultan seguir los objetivos.

La opción viene desactivada. El menú y la consola modifican los mismos ajustes archivados. Para usar un archivo, copia bo1_motion.example.ini a bo1_motion.ini en NexoBO1/config. Conserva la sección [motion] y solo las claves que quieras fijar. Guarda el archivo de texto con decimales separados por punto. El motor vuelve a leerlo al detectar una modificación, aproximadamente una vez por segundo. Las claves presentes se aplican también al arrancar. Un valor fuera de rango invalida la actualización completa.

| Clave | Dvar | Inicial | Uso |
|---|---|---|---|
| enabled | r_filmicMotionBlur | 0 | 0 apaga, 1 enciende |
| strength | r_filmicMotionBlurStrength | 1 | 0–2 equivale a 0–200 % |
| quality | r_filmicMotionBlurQuality | 1 | 0 baja, 1 media, 2 alta. Son 8, 16 o 24 muestras por píxel con movimiento |
| shutter_angle | r_filmicMotionBlurShutter | 180 | 0–360 grados. Con 180° se expone durante medio fotograma |
| normalize | r_filmicMotionBlurNormalize | 1 | 0 sigue la duración del fotograma, 1 usa la referencia con factor limitado a 0.25–2.5 |
| reference_fps | r_filmicMotionBlurReferenceFPS | 60 | 24–240 FPS |
| max_radius_1080p | r_filmicMotionBlurRadius | 24 | 2–48 píxeles, escalados según la altura de cada vista, con tope de 128 |
| viewmodel_scale | r_filmicMotionBlurViewmodelScale | 0.35 | 0–1 para el movimiento aparente del arma |
| viewmodel_z_threshold | r_filmicMotionBlurNear | 12 | 0–64 unidades de cercanía |
| camera_cut_threshold | r_filmicMotionBlurCut | 128 | 8–1024 unidades de desplazamiento por cuadro |
| per_object | r_filmicMotionBlurPerObject | 0 | 1 activa la trayectoria de mallas visibles. Aumenta el trabajo de CPU y GPU |

## Implementación y límites

Integración directa en las compilaciones Win32 de Campaña/Zombis y Multijugador. Se usan los parámetros de vista, superficies y dvars del motor compilado. No se instala un proxy de DirectX ni se buscan direcciones por firmas en un ejecutable comercial. Las variables y materiales antiguos de motionblur están registrados en este árbol, pero carecen de una pasada de movimiento de cámara conectada al renderizador. Los efectos de daño y visión doble son independientes.

El pase se ejecuta después de la geometría, transparencias y emisivos, antes de los marcadores, efectos de película y HUD. Cada vista guarda matrices sin la fluctuación de SMAA. Los cambios de mapa, teletransportes, cambio de sujeto, cortes grandes, huecos de tiempo o de fotograma y cambios de tamaño invalidan la continuidad. El primer fotograma válido restablece la referencia. El modo apagado omite las copias, los dibujos y los cambios de estado de este efecto. Los recursos temporales pueden quedar reservados hasta el reinicio de Direct3D.

El shader calcula el desplazamiento en píxeles partiendo de FloatZ y de la transformación entre vistas. Almacena medio recorrido de obturación en G16R16F. TileMax horizontal y vertical, NeighborMax direccional y reconstrucción de profundidad suave con ruido de gradiente intercalado operan sobre el color del cuadro actual. Para superficies de 8 bits se aplica la curva sRGB por muestra. Se conserva el alfa de escena. La cámara de misil usa su renderizado habitual.

En modo por objeto el motor conserva por vista las posiciones de los vértices rígidos y las posiciones deformadas por los huesos del juego. Comprueba la superficie visible contra la profundidad resuelta en el shader. Máximo por vista de 512 superficies y 65 536 vértices, con 8192 por superficie. El modo de cámara cubre superficies nuevas, cambios de LOD, geometría sin identidad estable, partículas sin malla y los casos que exceden esos límites. El arma recibe escala por profundidad, sin seguimiento independiente de cada hueso de primera persona.

Los shaders se compilan con FXC del SDK de Windows. Para regenerar el encabezado se ejecuta `python -B tools/filmic_shaders.py` desde la raíz. La compilación embebe los programas y comprueba el presupuesto de instrucciones. La prueba de política y reproyección está en tools/tests/filmic_motion.cpp.

Referencias del filtro y de la plataforma en [McGuire et al.](https://casual-effects.com/research/McGuire2012Blur/McGuire12Blur.pdf), [Guertin et al.](https://research.nvidia.com/publication/2013-11_fast-and-stable-feature-aware-motion-blur-filter) y [Microsoft Direct3D 9](https://learn.microsoft.com/windows/win32/direct3dhlsl/dx9-graphics-reference-asm-ps-instructions-ps-3-0).
