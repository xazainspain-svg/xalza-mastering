# XAZA Bus Comp 1.4.0 (catálogo 020)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XBc1

Compresor de bus estéreo con controles escalonados, detector enlazado y release automático. Diseño propio: no se modela ningún circuito. Latencia 0.

## Botón BREATHE IN TIME
Mide el tempo y hace que el compresor respire con él. Pulsa el botón, dale al play y espera 10 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Threshold** −40 … 0 dBFS. **Ratio** 1.5 / 2 / 4 / 10 :1. **Attack** 0.1 / 0.3 / 1 / 3 / 10 / 30 ms. **Release** 0.1 / 0.3 / 0.6 / 1.2 s o **Auto**.
- **Topology**: Feed-Forward (el detector lee la entrada; ratio exacto) o Feedback (lee la salida; más suave, ratio efectivo 2 − 1/R).
- **SC HPF** Off / 60 / 90 / 150 Hz (solo en el detector). **Makeup** 0 … +20 dB. **Mix** (paralelo, sin desfase). Bypass con fundido. 8 presets.
- Vista: curva estática real (incluido el modo Feedback) con el nivel de entrada, historial de reducción y medidor de aguja (integración 300 ms).

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Curva estática: error 0,0000 dB frente a la teoría en los 8 casos (4 ratios × 2 topologías). Ratio medido por encima de la rodilla: 1,5 / 2 / 4 / 10 (FF) y 1,333 / 1,5 / 1,75 / 1,9 (FB).
- Tiempos (63 % en dB): ataque 0,104 / 1,000 / 10,02 / 30,00 ms; release 100 / 300 / 600 / 1200 ms.
- Auto: recuperación 150 ms tras un golpe de 50 ms y 1500 ms tras 5 s de compresión sostenida.
- Por debajo de la rodilla y con Mix 0 la salida es la entrada bit a bit. Independiente del tamaño de bloque.
- CPU a 48 kHz: 0,27 % (FF) y 0,36 % (FB) de un núcleo. pluginval nivel 10 OK.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
