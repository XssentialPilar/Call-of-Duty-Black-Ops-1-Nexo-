# Audio espacial de NEXO

Hay 128 valores de `layout`. Escribe el nombre exacto en la sección `[audio]` de `config/bo1_spatial_master.ini`. Para usar la distribución que detecta el juego en Windows, conserva `layout=auto`. Si cambias el cableado, comprueba primero cada canal con el volumen bajo.

El total de la tabla incluye los canales de efectos de baja frecuencia (LFE). Indica las salidas lógicas antes de cambiar `lfe_mode`. Para reproducir una plantilla de 64 salidas discretas necesitas una interfaz y un controlador que reciban esos 64 canales. El procesamiento integrado de 32 bits admite hasta 16 canales y orden 4. Las distribuciones mayores, las señales Ambisonics y WFS requieren el proceso de 64 bits con `mode=daemon_x64`. El motor trabaja a 48 kHz.

Las posiciones son nominales. Los nombres de salas, formatos comerciales y sistemas de sonido identifican modelos geométricos de referencia. La instalación real necesita calibración. Los filtros estéreo son aproximaciones propias. La tabla no implica certificación, compatibilidad con códecs propietarios ni mediciones de esos recintos. La demanda de CPU aumenta con las voces activas y la cantidad de salidas.

## Altavoces y auriculares

| Valor de `layout` | Total | LFE | Distribución |
|---|---:|---:|---|
| `1.0_Mono` | 1 | 0 | Centro frontal |
| `2.0_Stereo` | 2 | 0 | Par a ±30° |
| `2.0_Binaural_HRTF` | 2 | 0 | Auriculares con respuesta binaural |
| `2.0_Transaural_XTC` | 2 | 0 | Cancelación cruzada de primer orden para altavoces simétricos |
| `2.0_Crossfeed_BS2B` | 2 | 0 | Mezcla cruzada con filtro de paso bajo para auriculares |
| `2.0_Matrix_PLIIx` | 2 | 0 | Par Lt/Rt aproximado por diferencia de fase trasera |
| `2.1` | 3 | 1 | 2 a nivel de escucha |
| `3.0_LCR` | 3 | 0 | 3 a nivel de escucha |
| `3.1` | 4 | 1 | 3 a nivel de escucha |
| `4.0_Quad` | 4 | 0 | Dos frontales y dos traseros |
| `4.0_LCRS` | 4 | 0 | Tres frontales y un central trasero |
| `4.1` | 5 | 1 | 4 a nivel de escucha |
| `5.0` | 5 | 0 | 5 a nivel de escucha |
| `2.1.2` | 5 | 1 | 2 a nivel de escucha, 2 elevados |
| `3.0.2` | 5 | 0 | 3 a nivel de escucha, 2 elevados |
| `5.1` | 6 | 1 | 5 a nivel de escucha |
| `3.1.2` | 6 | 1 | 3 a nivel de escucha, 2 elevados |
| `4.0.2` | 6 | 0 | 4 a nivel de escucha, 2 elevados |
| `6.0_70mm_ToddAO` | 6 | 0 | Cinco de pantalla y uno trasero |
| `6.0_IMAX` | 6 | 0 | Cinco a nivel de escucha y uno elevado al frente |
| `6.1` | 7 | 1 | 6 a nivel de escucha |
| `7.0` | 7 | 0 | 7 a nivel de escucha |
| `4.1.2` | 7 | 1 | 4 a nivel de escucha, 2 elevados |
| `7.1` | 8 | 1 | 7 a nivel de escucha |
| `5.1.2` | 8 | 1 | 5 a nivel de escucha, 2 elevados |
| `3.1.4` | 8 | 1 | 3 a nivel de escucha, 4 elevados |
| `4.0.4` | 8 | 0 | 4 a nivel de escucha, 4 elevados |
| `7.1_SDDS` | 8 | 1 | Cinco de pantalla y dos laterales |
| `4.1.4` | 9 | 1 | 4 a nivel de escucha, 4 elevados |
| `5.1.4` | 10 | 1 | 5 a nivel de escucha, 4 elevados |
| `7.1.2` | 10 | 1 | 7 a nivel de escucha, 2 elevados |
| `Auro_9.1` | 10 | 1 | Base de 5.1 y cuatro elevados |
| `Auro_10.1` | 11 | 1 | Base de 5.1, cuatro elevados y uno cenital |
| `6.1.4` | 11 | 1 | 6 a nivel de escucha, 4 elevados |
| `ITU_SystemE_11ch` | 11 | 1 | ITU E con 4 superiores, 5 medios y 1 inferior |
| `7.1.4` | 12 | 1 | 7 a nivel de escucha, 4 elevados |
| `5.1.6` | 12 | 1 | 5 a nivel de escucha, 6 elevados |
| `9.1.2` | 12 | 1 | 9 a nivel de escucha, 2 elevados |
| `Auro_11.1` | 12 | 1 | Base de 5.1, cinco elevados y uno cenital |
| `THX_10.2` | 12 | 2 | Dos frontales anchos, centro trasero y dos elevados |
| `IMAX_12.0` | 12 | 0 | Siete a nivel de escucha y cinco elevados |
| `ITU_SystemF_12ch` | 12 | 2 | ITU F con 3 superiores y 7 medios |
| `Sony_360RA_13ch` | 13 | 0 | Cinco medios, cinco elevados y tres bajos |
| `7.1.6` | 14 | 1 | 7 a nivel de escucha, 6 elevados |
| `9.1.4` | 14 | 1 | 9 a nivel de escucha, 4 elevados |
| `11.1.2` | 14 | 1 | 11 a nivel de escucha, 2 elevados |
| `Auro_13.1` | 14 | 1 | Base de 7.1, cinco elevados y uno cenital |
| `7.1.4.2` | 14 | 1 | 7 a nivel de escucha, 4 elevados, 2 inferiores |
| `9.1.6` | 16 | 1 | 9 a nivel de escucha, 6 elevados |
| `11.1.4` | 16 | 1 | 11 a nivel de escucha, 4 elevados |
| `7.1.8` | 16 | 1 | 7 a nivel de escucha, 8 elevados |
| `9.1.4.2` | 16 | 1 | 9 a nivel de escucha, 4 elevados, 2 inferiores |
| `9.1.7_VoG` | 17 | 1 | Seis elevados y uno cenital |
| `11.1.6` | 18 | 1 | 11 a nivel de escucha, 6 elevados |
| `9.1.8` | 18 | 1 | 9 a nivel de escucha, 8 elevados |
| `13.1.4` | 18 | 1 | 13 a nivel de escucha, 4 elevados |
| `11.1.8` | 20 | 1 | 11 a nivel de escucha, 8 elevados |
| `13.1.6` | 20 | 1 | 13 a nivel de escucha, 6 elevados |
| `15.1.4` | 20 | 1 | 15 a nivel de escucha, 4 elevados |
| `13.1.8` | 22 | 1 | 13 a nivel de escucha, 8 elevados |
| `15.1.6` | 22 | 1 | 15 a nivel de escucha, 6 elevados |
| `22.2_ITU_SystemH` | 24 | 2 | ITU H con 9 superiores, 10 medios y 3 inferiores en orden UHD |
| `15.1.8` | 24 | 1 | 15 a nivel de escucha, 8 elevados |
| `13.1.10` | 24 | 1 | 13 a nivel de escucha, 10 elevados |
| `16.2.6` | 24 | 2 | 16 a nivel de escucha, 6 elevados |
| `24.0_Dome` | 24 | 0 | Anillos de 10, 8 y 5 más el cenit |
| `11.2.8.3` | 24 | 2 | 11 a nivel de escucha, 8 elevados, 3 inferiores |
| `Domo_Hemisferico_24ch` | 24 | 0 | Misma geometría que 24.0_Dome |

## Recintos y arreglos de más de 24 salidas

| Valor de `layout` | Total | LFE | Distribución |
|---|---:|---:|---|
| `15.1.10` | 26 | 1 | 15 a nivel de escucha, 10 elevados |
| `17.1.8` | 26 | 1 | 17 a nivel de escucha, 8 elevados |
| `17.1.10` | 28 | 1 | 17 a nivel de escucha, 10 elevados |
| `19.1.8` | 28 | 1 | 19 a nivel de escucha, 8 elevados |
| `19.1.10` | 30 | 1 | 19 a nivel de escucha, 10 elevados |
| `21.1.10` | 32 | 1 | 21 a nivel de escucha, 10 elevados |
| `18.4.10` | 32 | 4 | 18 a nivel de escucha, 10 elevados |
| `AuroMax_32ch` | 32 | 2 | Quince medios, catorce elevados y uno cenital |
| `Domo_32ch` | 32 | 0 | Anillos de 12, 10, 6 y 3 más el cenit |
| `24.1.10` | 35 | 1 | 24 a nivel de escucha, 10 elevados |
| `24.4.10` | 38 | 4 | 24 a nivel de escucha, 10 elevados |
| `ZKM_Kubus_43ch` | 43 | 0 | Anillos de 14, 14, 8 y 6 más el cenit |
| `SonicLab_48ch` | 48 | 0 | Anillos de 8, 16, 16 y 8 |
| `Dolby_Atmos_Cinema_64ch` | 64 | 6 | 5 de pantalla, 22 envolventes, 24 en el techo y 7 auxiliares |
| `WFS_Perimeter_64ch` | 64 | 0 | Cuadrado de 4 m por lado, 16 elementos por lado |
| `WFS_Perimeter_128ch` | 128 | 0 | Cuadrado de 4 m por lado, 32 elementos por lado |

## Ambisonics esférico y de orden mixto

| Valor de `layout` | Total | LFE | Distribución |
|---|---:|---:|---|
| `FOA_4ch` | 4 | 0 | Orden 1 completo |
| `MOA_H3V1_8ch` | 8 | 0 | Orden 3 horizontal y 1 vertical |
| `2OA_9ch` | 9 | 0 | Orden 2 completo |
| `MOA_H4V2_13ch` | 13 | 0 | Orden 4 horizontal y 2 vertical |
| `3OA_16ch` | 16 | 0 | Orden 3 completo |
| `MOA_H5V3_20ch` | 20 | 0 | Orden 5 horizontal y 3 vertical |
| `MOA_H7V3_24ch` | 24 | 0 | Orden 7 horizontal y 3 vertical |
| `4OA_25ch` | 25 | 0 | Orden 4 completo |
| `MOA_H8V4_33ch` | 33 | 0 | Orden 8 horizontal y 4 vertical |
| `5OA_36ch` | 36 | 0 | Orden 5 completo |
| `MOA_H9V5_44ch` | 44 | 0 | Orden 9 horizontal y 5 vertical |
| `6OA_49ch` | 49 | 0 | Orden 6 completo |
| `7OA_64ch` | 64 | 0 | Orden 7 completo |

## Ambisonics horizontal

| Valor de `layout` | Total | LFE | Distribución |
|---|---:|---:|---|
| `2D_1OA_3ch` | 3 | 0 | Orden 1 horizontal |
| `2D_2OA_5ch` | 5 | 0 | Orden 2 horizontal |
| `2D_3OA_7ch` | 7 | 0 | Orden 3 horizontal |
| `2D_4OA_9ch` | 9 | 0 | Orden 4 horizontal |
| `2D_5OA_11ch` | 11 | 0 | Orden 5 horizontal |
| `2D_6OA_13ch` | 13 | 0 | Orden 6 horizontal |
| `2D_7OA_15ch` | 15 | 0 | Orden 7 horizontal |
| `2D_8OA_17ch` | 17 | 0 | Orden 8 horizontal |
| `2D_9OA_19ch` | 19 | 0 | Orden 9 horizontal |
| `2D_10OA_21ch` | 21 | 0 | Orden 10 horizontal |
| `2D_11OA_23ch` | 23 | 0 | Orden 11 horizontal |
| `2D_12OA_25ch` | 25 | 0 | Orden 12 horizontal |
| `2D_13OA_27ch` | 27 | 0 | Orden 13 horizontal |
| `2D_14OA_29ch` | 29 | 0 | Orden 14 horizontal |
| `2D_15OA_31ch` | 31 | 0 | Orden 15 horizontal |
| `2D_16OA_33ch` | 33 | 0 | Orden 16 horizontal |
| `2D_17OA_35ch` | 35 | 0 | Orden 17 horizontal |
| `2D_18OA_37ch` | 37 | 0 | Orden 18 horizontal |
| `2D_19OA_39ch` | 39 | 0 | Orden 19 horizontal |
| `2D_20OA_41ch` | 41 | 0 | Orden 20 horizontal |
| `2D_21OA_43ch` | 43 | 0 | Orden 21 horizontal |
| `2D_22OA_45ch` | 45 | 0 | Orden 22 horizontal |
| `2D_23OA_47ch` | 47 | 0 | Orden 23 horizontal |
| `2D_24OA_49ch` | 49 | 0 | Orden 24 horizontal |
| `2D_25OA_51ch` | 51 | 0 | Orden 25 horizontal |
| `2D_26OA_53ch` | 53 | 0 | Orden 26 horizontal |
| `2D_27OA_55ch` | 55 | 0 | Orden 27 horizontal |
| `2D_28OA_57ch` | 57 | 0 | Orden 28 horizontal |
| `2D_29OA_59ch` | 59 | 0 | Orden 29 horizontal |
| `2D_30OA_61ch` | 61 | 0 | Orden 30 horizontal |
| `2D_31OA_63ch` | 63 | 0 | Orden 31 horizontal |

## Plantillas personalizadas en Windows de 64 bits

Para comenzar desde una plantilla, asigna una de estas rutas a `layout`.

| Archivo | Punto de partida |
|---|---|
| [custom_layouts/22_2.json](config/custom_layouts/22_2.json) | 22.2 UHD con dos LFE |
| [custom_layouts/24_1_10.json](config/custom_layouts/24_1_10.json) | 35 salidas con diez canales superiores |
| [custom_layouts/atmos_cinema_64.json](config/custom_layouts/atmos_cinema_64.json) | 64 salidas con cuatro subgraves frontales y dos laterales |
| [custom_layouts/wfs_128.json](config/custom_layouts/wfs_128.json) | 128 posiciones sobre el perímetro cuadrado |

Guarda las variantes en `config/custom_layouts` junto a las plantillas. Usa un nombre terminado en `.json` y un archivo UTF-8 de hasta 1 MiB. Ejemplo de un par estéreo con las salidas físicas intercambiadas.

```json
{
  "name": "Estéreo con salidas invertidas",
  "speakers": [
    {"label":"FL","az":30,"el":0,"radius_m":2},
    {"label":"FR","az":-30,"el":0,"radius_m":2}
  ],
  "channel_remap": [2,1]
}
```

Cada entrada de `speakers` requiere una etiqueta única de hasta 23 bytes y dos ángulos. El acimut `az` o `azimuth_deg` va de −180° a 180°, con 0° al frente y valores positivos hacia la izquierda. La elevación `el` o `elevation_deg` va de −90° a 90°, con valores positivos hacia arriba. Evita altavoces en la misma dirección. Hasta ocho entradas pueden ser LFE.

| Campo opcional | Valor inicial | Intervalo o función |
|---|---:|---|
| `radius_m` | 2 | 0.1 a 27 m desde el punto de escucha |
| `delay_ms` | 0 | 0 a 200 ms |
| `trim_db` | 0 | −60 a +12 dB |
| `invert` | false | Invierte la polaridad |
| `small` | false | Activa el desvío de graves con un subwoofer |
| `lfe` | false | Marca un canal de efectos de baja frecuencia |
| `role` | vacío | Hasta 23 bytes. El valor `lfe` también marca al subwoofer |

El primer elemento de `channel_remap` indica el canal físico del primer altavoz. Asigna cada número de 1 al total exactamente una vez. Si también indicas `channel_remap` en el INI, el cableado del INI tiene prioridad. Mantén `lfe_mode=native` para conservar el orden del archivo.

## Cómo interpretar las señales

- El orden UHD de 22.2 es `FL FR FC LFE1 BL BR FLC FRC BC LFE2 SL SR TFL TFR TFC TC TBL TBR TSL TSR TBC BFC BFL BFR`. La geometría procede de [ITU-R BS.2051-3](https://www.itu.int/dms_pubrec/itu-r/rec/bs/R-REC-BS.2051-3-202205-I%21%21PDF-E.pdf) y el orden se basa en [ITU-R BS.2159-2, tabla 2](https://www.itu.int/dms_pub/itu-r/opb/rep/R-REP-BS.2159-2-2011-PDF-E.pdf#page=36).
- `spatializer=vbap3d` distribuye la señal entre triángulos de altavoces. `spatializer=allrad_hoa` usa una esfera de 1024 direcciones virtuales y pesos max-rE con `hoa_order` de 1 a 7 en el proceso de 64 bits. Ambas rutas normalizan la energía de los canales principales. El LFE se procesa por separado.
- Los formatos Ambisonics entregan coeficientes para un decodificador posterior. El orden completo usa ACN/SN3D con W igual a 1. El orden mixto conserva los grados completos hasta el orden vertical y luego los dos extremos de cada grado. El horizontal envía W y los pares seno y coseno de cada orden.
- Para los perímetros WFS usa `spatializer=wfs`. Las etiquetas con prefijo `WFS` definen las normales de los cuatro lados del cuadrado. La síntesis [WFS 2.5D](https://sfs.readthedocs.io/en/3.2/d_wfs/) usa retardos relativos, interpolación cúbica y filtrado de media derivada. Las fuentes internas se proyectan al exterior de la apertura para evitar singularidades. El resultado depende de la separación física entre altavoces y del punto de escucha.
