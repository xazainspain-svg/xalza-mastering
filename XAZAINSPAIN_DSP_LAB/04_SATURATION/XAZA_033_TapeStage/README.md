# XAZA Tape Stage 1.4.0 (catálogo 033)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XTa1

Etapa de saturación estilo cinta para buses de mezcla y mastering: preénfasis de agudos antes de la curva y su inverso exacto después (los agudos saturan antes que los graves), realce de graves (head bump) y pérdida de agudos según la velocidad, y un control de bias que inclina el brillo. Ganancia de pequeña señal 1: Input decide cuánto se satura, no el volumen. Sobremuestreo 8x (4x a 96 kHz, 2x a 192 kHz) con ADAA. Sin ruido, sin wow/flutter. Diseño propio: no se copia código, circuito, aspecto, marca ni presets de ningún producto.

## Botón ROUND THE PEAKS
Redondea los picos con la cinta para ganar margen sin limitador. Pulsa el botón, dale al play y espera 6 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Input** −12…+18 dB. **Speed** 15 ips (bump 50 Hz +2 dB, pérdida desde ~18 kHz) / 30 ips (bump 90 Hz +1,2 dB, más plano). **Bias** Under (más brillo y más saturación en agudos) / Normal / Over (más oscuro y suave).
- **Mix** 0–100 % sobre la entrada alineada. **Output** ±12 dB. Bypass con fundido y latencia compensada. 8 presets.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Mix 0: salida = entrada retrasada 63 muestras (@48 kHz), bit a bit.
- Respuesta a −60 dBFS = respuesta prevista (bump × paso bajo × inclinación) en las 6 combinaciones, ≤ 0,0052 dB; el preénfasis se cancela.
- Preénfasis (15 ips, input +6, −12 dBFS): H3 a 5 kHz −25,9 dBc frente a −34,3 dBc a 300 Hz.
- H3 a 1 kHz −12 dBFS sube con Input: −71,5 → −17,4 dBc (−12 → +18 dB); a −60 dBFS con +18 dB: −107,6 dBc.
- Alias 15 kHz a −3 dBFS: −133,1 / −119,4 / −83,5 dBc con Input +6 / +12 / +18.
- Bloques de cualquier tamaño: salida idéntica. CPU 5,7 % de un núcleo @48 kHz. ASan/UBSan limpio. pluginval nivel 10: 4/4 SUCCESS.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
