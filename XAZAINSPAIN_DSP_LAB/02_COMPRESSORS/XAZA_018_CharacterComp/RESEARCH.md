# RESEARCH — XAZA Character Comp

- Referencia funcional (catálogo 018): compresores de carácter con un juego amplio de ratios (incluido 1:1 para solo color y un modo de limitación extrema), modos de distorsión de 2.º y 3.er armónico y filtros/énfasis en el detector. Solo funciones; no se ha modelado ni copiado circuito, aspecto, marca, nombres de modo propios del equipo ni presets.
- Curvas: Core `compressorGainDb`, rodillas 8 / 4 / 0 dB por elección propia. **HIPÓTESIS** de ajuste.
- Armónicos: tanh asimétrica (pares dominantes) y simétrica (impares) con ADAA de 1.er orden (Parker, Zavalishin, Le Bihan, DAFx-16) y 4x; niveles medidos en TEST_REPORT.md (**MEDIDO**). **NO VERIFICADO** frente a hardware.
- Énfasis del detector (HP 100 Hz, campana +6 dB a 6,5 kHz): elección propia; efecto medido (**MEDIDO**).
