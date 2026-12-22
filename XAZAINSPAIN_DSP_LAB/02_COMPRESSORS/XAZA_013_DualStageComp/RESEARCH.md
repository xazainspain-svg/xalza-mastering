# RESEARCH — XAZA Dual Stage Comp

- Referencia funcional (catálogo 013): compresores de mastering con dos etapas de compresión de carácter distinto en serie (una lenta y suave, otra rápida) y color de salida seleccionable. Solo funciones; no se ha modelado circuito ni copiado aspecto, marca, nombres ni presets.
- Etapa 1 con dos seguidores (0,6 rápido / 0,4 lento): diseño propio; pesos y tiempos = **HIPÓTESIS** de ajuste. Efecto **MEDIDO** en TEST_REPORT.md.
- Color: tanh asimétrica (pares) y simétrica (impares) con ADAA de 1.er orden (Parker, Zavalishin, Le Bihan, DAFx-16) y 4x; niveles **MEDIDOS**. **NO VERIFICADO** frente a hardware.
- Curvas: Core `compressorGainDb` (**MEDIDO**: 0,0000 dB frente a la fórmula).
