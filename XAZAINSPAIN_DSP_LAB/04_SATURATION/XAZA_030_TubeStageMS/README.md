# XAZA Tube Stage MS 1.4.0 (catálogo 030)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XTv1

Saturación de dos etapas en serie para mastering, en estéreo o Mid/Side con cantidad independiente para Mid y Side. Etapa 1 "triodo": curva asimétrica (armónicos pares, según Bias). Etapa 2 "pentodo": curva simétrica (armónicos impares). Ganancia de pequeña señal = 1 en cualquier ajuste: el Drive cambia el color, no el volumen de señales débiles. Sobremuestreo 8x (4x a 96 kHz, 2x a 192 kHz) con antialias ADAA. Diseño propio: no se copia código, circuito, aspecto, marca ni presets de ningún producto.

## Botón WARM CENTRE, CLEAN SIDES
Calienta el centro (voz, bombo, bajo) y deja limpios los lados. Pulsa el botón, dale al play y espera 8 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Triode** 0–24 dB, **Bias** 0–100 % (0 = simétrico, sin pares), **Pentode** 0–24 dB.
- **Mode** Stereo / Mid/Side. **Mix Mid** (en Stereo: ambos canales) y **Mix Side** 0–100 %: mezcla del residuo de color sobre la señal seca alineada. **Output** ±12 dB. Bypass con fundido y latencia compensada. 8 presets.
- Pantalla: curva de transferencia real y armónicos exactos (DFT) de un seno de −6 dBFS con el ajuste actual.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Mix 0: salida = entrada retrasada 63 muestras (@48 kHz), bit a bit.
- Ganancia a −60 dBFS con cualquier drive 0–24 dB: dentro de ±0,0006 dB.
- Bias 0 o pentodo solo: H2 −218 dBc (solo impares). Bias 50 %, triodo +12: H2 −19,8 dBc.
- THD a −12 dBFS sube con el drive: −32,8 → −9,6 dB (drives 0 → 24).
- Alias de un seno de 15 kHz a −3 dBFS (máximo bajo 20 kHz): −137,4 dBc (drives +6), −94,6 dBc (+12), −48,5 dBc (+24, extremo).
- M/S con Mix Side 0: lado puro intacto (error 1,4·10⁻⁸). Bloques de cualquier tamaño: salida idéntica.
- CPU (ambas etapas, M/S): 9,1 % de un núcleo @48 kHz, 8,8 % @96 kHz. ASan/UBSan limpio. pluginval nivel 10: ver TEST_REPORT.md.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
