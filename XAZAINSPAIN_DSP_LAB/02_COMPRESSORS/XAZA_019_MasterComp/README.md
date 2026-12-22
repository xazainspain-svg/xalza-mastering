# XAZA Master Comp 1.3.0 (catálogo 019)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XMa1

Compresor transparente de mastering con dos detectores: RMS y pico, cada uno con su propio release. El control Crest decide cuánto pesan los picos frente al nivel RMS. Latencia 0. Diseño propio: no se copia código, aspecto ni presets de ningún producto.

## Botón MASTER GLUE
Pega el máster con la compresión mínima que ya se nota. Pulsa el botón, dale al play y espera 10 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Threshold** −40 … 0 dB, **Ratio** 1:1 … 20:1, **Knee** continuo 0 … 24 dB.
- **Attack** 0,1 … 100 ms (bajada de la ganancia).
- **Peak Release** 5 … 1000 ms (detector de pico, ataque instantáneo). **RMS Release** 20 … 3000 ms (detector RMS, ventana 10 ms).
- **Crest** 0 … 30 dB: un pico manda solo si supera el nivel RMS en más de Crest. 0 dB = detector de pico; 30 dB = prácticamente solo RMS.
- **Stereo Link** 0 … 100 %: 0 % cada canal comprime con su nivel; 100 % ambos siguen al más alto.
- **Output** −12 … +24 dB, **Mix** 0 … 100 % (paralelo sin latencia). Bypass con fundido. 8 presets.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Por debajo de la rodilla la salida es idéntica a la entrada, bit a bit.
- Curva estática con rodillas 0 / 6 / 12 / 24 dB: error 0,0000 dB frente a la fórmula.
- Release del detector de pico (200 ms): la compresión termina a los 690,5 ms; teoría 690,8 ms.
- Release del detector RMS (500 ms): 418,4 ms; modelo continuo 418,6 ms. Cada release actúa por separado.
- Clics a −0,9 dBFS sobre un seno de −26 dB RMS: Crest 6 reduce hasta 3,88 dB el seno; Crest 24 no lo toca (−0,0000 dB).
- Stereo Link 0 %: canal bajo sin cambio (0,00000 dB). 100 %: mismo gain en los dos canales. 50 %: −7,500 dB, igual a la fórmula.
- Mix 0 = entrada exacta; salida idéntica con bloques de 512, 37 y 1 muestras.
- CPU a 48 kHz: 0,5 % de un núcleo. ASan/UBSan limpio. pluginval nivel 10 OK.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
