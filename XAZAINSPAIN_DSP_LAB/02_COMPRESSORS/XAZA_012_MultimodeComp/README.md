# XAZA Multimode Comp 1.3.0 (catálogo 012)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XMm1

Compresor de mastering y bus con tres modos de suavizado de la ganancia, filtro de sidechain y modos estéreo Link / M-S / Dual. Latencia 0. Diseño propio: no se copia código, aspecto, nombres de modos ni presets de ningún producto.

## Botón PICK THE MODE
Prueba los tres modos a igual compresión y deja el más natural. Pulsa el botón, dale al play y espera 8 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Threshold** −40 … 0 dB, **Ratio** 1:1 … 10:1, **Knee** 0 … 18 dB. Detector: media cuadrática de 1 ms.
- **Attack** 0,05 … 100 ms, **Release** 10 … 2000 ms.
- **Mode**: Clean (un polo), Program (el release se alarga con la reducción: ×2 a 12 dB, ×3 a 24 dB), Smooth (dos etapas de medio tiempo cada una: esquinas más redondas y menos rizado).
- **SC HPF** Off / 20 … 500 Hz (pasa-altos de 2.º orden delante del detector).
- **Stereo**: Link (los dos canales siguen al más alto), M/S (Mid y Side por separado), Dual (L y R por separado).
- **Output** −12 … +24 dB, **Mix** 0 … 100 % (paralelo sin latencia). Bypass con fundido. 8 presets.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Por debajo de la rodilla: salida = entrada en los 9 casos modo × estéreo (bit a bit en Link/Dual; M/S error < 1e-8 por el redondeo de la matriz).
- Curva estática igual en los 3 modos: error 0,0000 dB frente a la fórmula (rodillas 0 y 12 dB).
- Clean: release de −20 dB a −20/e dB en 100,00 ms (ajuste 100 ms). Ataque 63 % en 5,25 ms (ajuste 5 ms + ventana del detector).
- Program, release 200 ms, de 24 a 3 dB de reducción: 765,9 ms (fórmula 765,9); Clean 415,9 ms (teoría 415,9).
- 50 Hz a −6 dBFS, ataque 1 ms, release 30 ms: THD Clean −30,7 dB, Program −36,1 dB, Smooth −37,7 dB.
- SC HPF 200 Hz: un seno de 50 Hz pasa de −12,71 dB de ganancia a 0,00 dB.
- M/S: Side bajo un Mid fuerte sin cambio (−0,0000 dB); con Link baja 18,11 dB. Dual: canal bajo sin cambio.
- Mix 0 = entrada exacta; salida idéntica con bloques de 512, 37 y 1 muestras.
- CPU a 48 kHz: 0,6–0,8 % de un núcleo. ASan/UBSan limpio. pluginval nivel 10 OK.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
