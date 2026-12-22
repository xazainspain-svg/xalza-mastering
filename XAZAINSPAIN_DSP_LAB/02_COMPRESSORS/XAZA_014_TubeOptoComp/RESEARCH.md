# RESEARCH — XAZA Tube Opto Comp

- Referencia funcional (catálogo 014): compresores ópticos de válvula para mastering con umbral, ratio, ataque y release continuos y respuesta suave dependiente del programa. Solo funciones; no se ha modelado circuito ni célula, ni copiado aspecto, marca, nombres ni presets.
- Memoria del release (×(1 + 4m), carga 2 s, descarga 5 s): diseño propio; constantes = **HIPÓTESIS** de ajuste. Efecto **MEDIDO** en TEST_REPORT.md.
- Color: tanh asimétrica con ADAA de 1.er orden (Parker, Zavalishin, Le Bihan, DAFx-16) y 4x; niveles **MEDIDOS**. **NO VERIFICADO** frente a hardware.
- Curvas: Core `compressorGainDb` (**MEDIDO**: 0,0000 dB frente a la fórmula).
