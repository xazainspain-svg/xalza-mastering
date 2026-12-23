# XAZA Iron Stage 1.4.0 (catálogo 034)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XIr1

Saturación estilo transformador para buses de mezcla y mastering: los graves se enfatizan antes de la curva del núcleo y se restituyen con el inverso exacto después, así los graves saturan antes que los agudos (como el flujo en un núcleo). Dos núcleos (Nickel limpio, Steel con más pares y saturación más temprana) y tres anchos de banda. Ganancia de pequeña señal 1. Sobremuestreo 8x (4x a 96 kHz, 2x a 192 kHz) con ADAA. Modelo estático, sin histéresis. Diseño propio: no se copia código, circuito, aspecto, marca ni presets de ningún producto.

## Botón THICKEN THE LOWS
Da armónicos propios al grave y elige el núcleo que menos cambia el resto. Pulsa el botón, dale al play y espera 6 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Drive** −12…+18 dB. **Core** Nickel (énfasis +6 dB bajo 120 Hz, asimetría 0,02) / Steel (+10 dB bajo 180 Hz, asimetría 0,08). **Bandwidth** Wide (plano) / Classic (paso bajo 24 kHz) / Vintage (16 kHz con leve realce previo).
- **Mix** 0–100 % sobre la entrada alineada. **Output** ±12 dB. Bypass con fundido y latencia compensada. 8 presets.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Mix 0: salida = entrada retrasada 63 muestras (@48 kHz), bit a bit.
- Respuesta a −60 dBFS = paso bajo previsto en las 6 combinaciones, ≤ 0,0053 dB (el énfasis se cancela).
- Drive +6, −12 dBFS: H3 a 50 Hz −19,8 dBc frente a −34,1 a 2 kHz; H2 a 50 Hz Nickel −41,3, Steel −29,4 dBc.
- H3 a 1 kHz −12 dBFS: −69,6 → −15,5 dBc (Drive −12 → +18); a −60 dBFS con +18: −105,6 dBc.
- Alias 15 kHz a −3 dBFS: −137,5 / −132,5 / −103,8 dBc con Drive +6 / +12 / +18.
- Bloques de cualquier tamaño: salida idéntica. CPU 5,2 % de un núcleo @48 kHz. ASan/UBSan limpio. pluginval nivel 10: 4/4 SUCCESS.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
