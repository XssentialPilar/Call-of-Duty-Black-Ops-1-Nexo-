#pragma once

// UI strings use the native Western T5 single-byte character set.
namespace Bo1SmaaUi {
constexpr int limit(int available){return available<0?0:available>4?4:available;}
constexpr int effective(int selected,int available){
    return limit(selected)<limit(available)?limit(selected):limit(available);
}
constexpr bool temporal(int mode){return mode==2 || mode==4;}

struct Copy {const char *label,*impact,*help;};
inline const Copy &description(int selected,int available,bool es){
    static constexpr Copy labels[][2]={
        {{"OFF","","Select a quality level to smooth jagged edges."},
         {"DESACTIVADO","","Elige la calidad del suavizado de bordes."}},
        {{"LOW (SMAA 1x)","GPU IMPACT: LOW","Smooths jagged edges while retaining maximum sharpness. Minimal performance cost."},
         {"BAJO (SMAA 1x)","IMPACTO EN GPU: BAJO","Suaviza los bordes dentados b\xE1sicos manteniendo la m\xE1xima nitidez. Consumo m\xEDnimo."}},
        {{"MEDIUM (SMAA T2x)","GPU IMPACT: MEDIUM","Reduces flicker on distant objects and moving foliage. Balances image quality and performance."},
         {"MEDIO (SMAA T2x)","IMPACTO EN GPU: MEDIO","Reduce el parpadeo en objetos lejanos y vegetaci\xF3n en movimiento. Excelente equilibrio entre calidad y rendimiento."}},
        {{"HIGH (SMAA S2x)","GPU IMPACT: HIGH","Sharpens complex geometry without temporal smoothing. Uses more graphics memory."},
         {"ALTO (SMAA S2x)","IMPACTO EN GPU: ALTO","Mejora la definici\xF3n de geometr\xED" "a compleja sin suavizado temporal. Mayor consumo de memoria gr\xE1" "fica."}},
        {{"ULTRA (SMAA 4x)","GPU IMPACT: HIGH","Combines spatial and temporal smoothing to reduce jagged edges and flicker. Requires a powerful graphics card."},
         {"ULTRA (SMAA 4x)","IMPACTO EN GPU: ALTO","Combina suavizado espacial y temporal para eliminar casi por completo los dientes de sierra y el parpadeo. Requiere tarjeta gr\xE1" "fica potente."}},
        {{"UNAVAILABLE","","SMAA is unavailable with the current graphics settings."},
         {"NO DISPONIBLE","","SMAA no est\xE1 disponible con los ajustes de gr\xE1" "ficos actuales."}}
    };
    return labels[available>0?effective(selected,available):5][es?1:0];
}
}
