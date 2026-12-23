# XAZA Finish Limiter 1.4.0 (catálogo 051)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XFl1

Limitador de etapa final: Enhance opcional (sube despacio los pasajes flojos para dar densidad), limitador de lookahead de pico de muestra y reducción de palabra de salida con dither TPDF y noise shaping opcional. Diseño propio, inspiración solo funcional (catálogo 051): no se copia código, aspecto, marca ni presets de ningún producto.

## Botón READY TO DELIVER
Deja el archivo listo para MP3 y streaming: sin picos ocultos y con su dither. Pulsa el botón, dale al play y espera 10 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Input** 0–24 dB, **Ceiling** −12…0 dBFS (pico de muestra, dither incluido), **Release** 5–1000 ms, **Link**.
- **Enhance** 0–100 %: subida (ref/RMS)^(Enhance/2), hasta +6 dB, ref = techo − 6 dB, RMS de 300 ms.
- **Word Length** Off / 24 / 20 / 16 bit con dither TPDF; **Shaping** (1.er orden).
- **Gain Match** (escucha a igual nivel; con él activo el techo no se garantiza), **Delta**. Bypass con fundido y latencia compensada. 8 presets.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Latencia 96 muestras @48 kHz (2 ms). Sin Enhance ni dither y bajo el techo: copia retardada bit a bit.
- Techo: ruido y 60 Hz con +18 dB, Enhance 100 %, con y sin 16 bit shaped → −0,300000 / −6,000000 dBFS.
- Enhance 100 %: 1 kHz a −30 dBFS +6,000 dB, a −10 dBFS +3,523 dB (fórmula +3,505).
- Dither 16 bit TPDF: ruido −96,35 dBFS RMS (teoría −96,33), salida en la rejilla de 16 bit; con Shaping el ruido por debajo de ~2 kHz baja de −110,29 a −120,92 dBFS.
- CPU 0,82 % de un núcleo @48 kHz.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
