# XAZA Loudness Analyzer 1.3.0 (catálogo 058)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XLa1

Medidor de sonoridad para entrega: ITU-R BS.1770 / EBU R128. El audio pasa sin tocar (bit a bit, latencia 0).

## Botón WILL IT BE TURNED DOWN?
Dice cuánto bajará cada plataforma tu tema. Pulsa el botón, dale al play y espera 20 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Lecturas
Integrado (con compuerta absoluta −70 y relativa −10 LU), momentáneo (400 ms), corto plazo (3 s), máximos de ambos, rango de sonoridad LRA (EBU Tech 3342), true peak máximo (sobremuestreo hasta ≥ 192 kHz: 8x @44,1, 4x @48, 2x @96 kHz), pico de muestra, PLR (true peak − integrado), tiempo medido, historial de M y S (100 ms, hasta 10 min).

## Objetivos de entrega
Spotify −14 / −1, Apple Music −16 / −1, YouTube −14 / −1, Tidal −14 / −1, Amazon Music −14 / −2, Deezer −15 / −1 (LUFS / dBTP; valores de normalización publicados por fuentes públicas, **INFERIDO**: pueden cambiar), EBU R128 −23 / −1 y ATSC A/85 −24 / −2 (normas, CONFIRMADO), Club/CD −9 / −0,3 (referencia práctica, no norma), Custom. Muestra la diferencia al objetivo, la ganancia para llegar sin superar el true peak (sin limitar) y si el true peak se pasa.

Controles: Reset, Pause, Reset On Play (nueva medida al arrancar el transporte del DAW).

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- EBU Tech 3341 casos 1–5 a 44,1/48/96 kHz: error máximo 0,031 LU (tolerancia ±0,1).
- Casos 9 y 12 (constancia S y M): dentro de −23 ±0,1 (peor −22,958).
- EBU Tech 3342 casos 1–4: LRA 10,000 / 5,000 / 20,000 / 15,000 LU exactos.
- True peak casos 15–18 y a 0 dBTP: −6,000 / 0,000 dBTP en los 7 casos (tolerancia +0,2/−0,4).
- Lecturas idénticas con bloques de 1, 37, 512 y 4096 muestras; la señal no se modifica.
- CPU: 0,45 % @48 kHz, 0,84 % @192 kHz de un núcleo.
- pluginval nivel 10 (con interfaz) OK.

Mono: una sola entrada se mide como un canal (BS.1770); no se suma +3 dB de "dual mono".

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
