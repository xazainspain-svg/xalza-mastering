# XAZA Easy Maximizer 1.3.0 (catálogo 050)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XEm1

Maximizador de un solo mando: **Loudness** fija cuánto más fuerte suena y **Style** elige cómo se consigue. Diseño propio, inspiración solo funcional (catálogo 050): no se copia código, aspecto, marca ni presets de ningún producto.

## Botón HOW LOUD CAN IT GO?
Encuentra hasta dónde se puede subir antes de estropear el tema. Pulsa el botón, dale al play y espera 8 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Loudness** 0–100 % = 0–15 dB hacia el limitador. **Ceiling** −6…0 dBFS (pico de muestra).
- **Style**: Transparent (release 200 ms), Loud (40 ms), Punch (lookahead corto 0,5 ms, 80 ms), Wide (además hasta +3 dB de lado, medio intacto), De-ess (los agudos por encima de 5 kHz no superan al resto; máx. 12 dB).
- **Delta**. Bypass con fundido y latencia compensada. 8 presets.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Latencia 240 muestras @48 kHz. Loudness 0 y techo 0: copia retardada idéntica bit a bit.
- Loudness 25/50/100 %: +3,750/+7,500/+15,000 dB exactos bajo el techo.
- Techo: ruido y 60 Hz con Loudness 100 % → −0,300000 / −3,000000 dBFS en los 5 estilos.
- Wide a 100 %: medio +15,000 dB, lado +18,000 dB.
- De-ess: 7 kHz a −14 dBFS sobre 200 Hz a −20 → −17,26 dBFS (200 Hz sin cambio, −20,001); con los agudos 12 dB por debajo no actúa (−26,000).
- H3 de 50 Hz −6 dBFS al techo −1 con Loudness 100 %: Transparent −45,8, Loud −35,1, Punch −26,6 dBc.
- CPU 0,44 % de un núcleo @48 kHz.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
