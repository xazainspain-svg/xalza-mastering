# XAZA Opto Comp 1.4.0 (catálogo 017)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XOc1

Nivelador de dos controles con release dependiente del programa. Diseño propio: no se modela ninguna célula óptica ni circuito. Latencia 0.

## Botón HOLD EVERY WORD
Mantiene cada palabra de la voz a la misma distancia. Pulsa el botón, dale al play y espera 12 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Peak Reduction** 0 … 100 % (umbral de 0 a −40 dBFS). **Gain** 0 … +30 dB.
- **Mode**: Compress (ratio 3, rodilla 18 dB) o Limit (ratio 12, rodilla 8 dB).
- **SC HPF** Off / 60 / 90 / 150 Hz (solo en el detector). **Mix** (paralelo). Bypass con fundido. 8 presets.
- Detector RMS estéreo (5 ms). Ataque fijo ~10 ms. Release con memoria: tras un pico corto vuelve en décimas de segundo; tras compresión sostenida vuelve en dos etapas (rápida y luego lenta, segundos).

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Curva estática: error 0,0000 dB frente a la fórmula (Compress y Limit); pendiente 0,3333 y 0,0833.
- Release tras 50 ms de golpe: 90 % recuperado en 238 ms. Tras 8 s: 50 % en 141 ms y 90 % en 3478 ms (modelo 3466 ms).
- SC HPF 150 Hz con 50 Hz a −6 dBFS: reducción de 9,7 dB a 0,4 dB.
- Por debajo de la rodilla y con Mix 0 la salida es la entrada bit a bit. Independiente del tamaño de bloque.
- CPU a 48 kHz: 0,3–0,4 % de un núcleo. pluginval nivel 10 OK.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
