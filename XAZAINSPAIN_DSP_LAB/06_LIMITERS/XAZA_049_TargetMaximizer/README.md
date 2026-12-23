# XAZA Target Maximizer 1.4.0 (catálogo 049)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XTm1

Maximizador de mastering con ganancia automática hacia un objetivo de sonoridad (LUFS a corto plazo) y tres estilos de limitador que se diferencian en el lookahead. Diseño propio, inspiración solo funcional (catálogo 049): no se copia código, aspecto, marca ni presets de ningún producto.

## Botón HIT THE TARGET
Llega a tu objetivo de LUFS con el estilo que mejor conserva los golpes. Pulsa el botón, dale al play y espera 10 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Gain** 0–24 dB, **Ceiling** −12…0 dBFS (pico de muestra), **Release** 5–1000 ms.
- **Style**: Punch (lookahead 0,5 ms), Clean (2 ms), Smooth (5 ms). Latencia fija de 5 ms en los tres.
- **Auto Gain** + **Target** −20…−5 LUFS: mientras está activo, ajusta la ganancia hacia el objetivo; al apagarlo mantiene el ajuste alcanzado (se guarda en la sesión). **Reset** lo devuelve a 0 dB.
- **Link** 0–100 %, **Delta**. Bypass con fundido y latencia compensada. 8 presets.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Latencia 240 muestras @48 kHz. Bajo el techo: copia retardada idéntica bit a bit.
- Techo: ruido y 60 Hz con +18 dB → −0,300000 / −6,000000 dBFS en los tres estilos.
- H3 de 50 Hz (−6 dBFS, +12 dB al techo −1, release 100 ms): Punch −32,3, Clean −35,0, Smooth −44,9 dBc.
- Auto Gain: ruido, objetivo −12 LUFS → −12,00 LUFS a corto plazo tras 40 s (ajuste +12,62 dB); 5 s después de apagarlo el ajuste no cambia.
- CPU 0,56 % de un núcleo @48 kHz.
- Solo pico de muestra: para true peak, 045.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
