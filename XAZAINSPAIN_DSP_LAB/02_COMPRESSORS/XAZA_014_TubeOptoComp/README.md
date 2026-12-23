# XAZA Tube Opto Comp 1.4.0 (catálogo 014)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XTo1

Compresor óptico suave para mastering con controles continuos, release con memoria (más lento tras pasajes largos comprimidos) y color de etapa de salida ajustable. Latencia 47 muestras (constante, comunicada al host). Diseño propio: no se modela ningún circuito ni célula y no se copia aspecto, nombres ni presets.

## Botón EVEN BASS NOTES
Iguala las notas del bajo sin perder el ataque. Pulsa el botón, dale al play y espera 10 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Threshold** −40 … 0 dB, **Ratio** 1,5 … 10:1, rodilla fija de 10 dB. Detector RMS de 5 ms.
- **Attack** 0,5 … 300 ms. **Release** 50 … 5000 ms, multiplicado por (1 + 4·memoria). La memoria sube (2 s) mientras el nivel está más de 1 dB por encima de la curva y baja (5 s) cuando no; el medidor RELEASE MEMORY la muestra (×1 … ×5).
- **SC HPF** Off / 20 … 300 Hz. **Colour** 0 … 100 % (sobre todo 2.º armónico, 4x + ADAA, DC eliminado; 0 % no añade nada).
- **Stereo**: Link o M/S. **Output** −12 … +24 dB, **Mix** (paralelo alineado en latencia). Bypass con fundido. 8 presets.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Colour 0 y señal bajo la rodilla: salida = entrada retrasada 47 muestras, bit a bit.
- Curvas estáticas (1,5 / 3 / 10:1): error 0,0000 dB frente a la fórmula.
- Ataque 5 ms: 63 % a los 5,98 ms (la ventana RMS de 5 ms añade retardo).
- Release 200 ms, de −20 a −20/e dB: 253,7 ms tras 0,1 s de compresión; 848,4 ms tras 8 s.
- SC HPF 200 Hz: un seno de 50 Hz pasa de −11,96 dB de ganancia a 0,00 dB.
- Colour 100 % a −6 dBFS: H2 −23,4 dBc, H3 −28,8 dBc; a 50 % el H2 baja 6,021 dB (escala lineal). DC < −172 dBFS, alias con 15 kHz ≤ −127 dBc, ganancia en señal pequeña 0,0002 dB.
- M/S: el Side bajo un Mid fuerte no cambia; con Link baja 16,10 dB.
- Mix 0 = entrada retrasada exacta; salida idéntica con bloques de 512, 37 y 1 muestras.
- CPU a 48 kHz: 1,5 % (Colour 0) y 2,7 % (Colour 100 %) de un núcleo. ASan/UBSan limpio. pluginval nivel 10 OK.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
