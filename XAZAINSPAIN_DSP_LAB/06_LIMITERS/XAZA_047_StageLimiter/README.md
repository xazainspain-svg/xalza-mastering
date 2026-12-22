# XAZA Stage Limiter 1.3.0 (catálogo 047)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XSg1

Limitador transparente de dos etapas. Una etapa lenta asume la parte sostenida de la reducción y una rápida recoge el resto. La rápida mantiene cada muestra en o por debajo del techo. Incluye release automático, link, Delta y medidor de sonoridad (BS.1770) a la salida. Diseño propio, inspiración solo funcional (catálogo 047): no se copia código, aspecto, marca ni presets de ningún producto.

## Botón SLOW HAND, FAST HAND
Reparte el límite entre la etapa lenta y la rápida para que suene más limpio. Pulsa el botón, dale al play y espera 8 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Input** 0–24 dB, **Ceiling** −12…0 dBFS (pico de muestra).
- **Headroom** 0–6 dB: umbral de la etapa lenta sobre el techo (más bajo = la etapa lenta trabaja más).
- **Slow Release** 50–3000 ms, **Fast Release** 1–300 ms, **Auto** 0–100 %.
- **Link** 0–100 %, **Delta**. Bypass con fundido y latencia compensada. 8 presets.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Latencia 216 muestras @48 kHz (3 + 1,5 ms). Bajo el techo: copia retardada idéntica bit a bit.
- Techo: ruido y 60 Hz con +18 dB → −0,300000 / −6,000000 dBFS (también con headroom 0, 2 y 6 dB).
- Distorsión (50 Hz −6 dBFS, +12 dB al techo −1): H3 −24,9 dBc con solo la etapa rápida (headroom 6), −33,3 con headroom 2 y −48,7 con 0. Auto 100 % con headroom 2: −39,4 dBc.
- Medidor: seno de 1 kHz a −20 dBFS estéreo → −19,99 LUFS corto plazo (teórico −20,00).
- CPU 0,70 % de un núcleo @48 kHz.
- Solo pico de muestra: para true peak, 045.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
