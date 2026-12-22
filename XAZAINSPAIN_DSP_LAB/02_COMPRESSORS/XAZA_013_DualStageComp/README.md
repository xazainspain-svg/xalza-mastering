# XAZA Dual Stage Comp 1.3.0 (catálogo 013)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XDc1

Compresor de mastering de dos etapas en serie con comportamiento distinto y color de salida opcional. Etapa 1 lenta (RMS, recuperación que depende de cuánto duró el nivel alto) y etapa 2 rápida (pico, ratios escalonados). Latencia 47 muestras (constante, comunicada al host). Diseño propio: no se modela ningún circuito ni se copia aspecto, nombres o presets.

## Botón SHARE THE WORK
Reparte el trabajo entre las dos etapas para que ninguna se fuerce. Pulsa el botón, dale al play y espera 8 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Stage 1** on/off, **S1 Thresh** −40 … 0 dB. Ratio 2:1, rodilla 12 dB, detector RMS 10 ms. Ganancia = 0,6·rápido (ataque 10 ms / release 60 ms) + 0,4·lento (ataque 300 ms / release 1,5 s).
- **Stage 2** on/off, **S2 Thresh** −40 … 0 dB, **S2 Ratio** 1,2 / 1,5 / 2 / 3 / 4 / 6 :1 (rodilla 3 dB), **S2 Attack** 0,1 … 30 ms, **S2 Release** 50 … 2000 ms. Detector de pico tras la etapa 1.
- **Colour**: Clean, Warm (sobre todo armónicos pares) o Iron (impares). 4x con ADAA, DC eliminado, cambio con fundido.
- **Stereo**: Link o M/S (Mid y Side por separado).
- **Output** −12 … +24 dB, **Mix** (paralelo alineado en latencia). Bypass con fundido. 8 presets.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Etapas apagadas (a −1 dBFS) o señal bajo los umbrales: salida = entrada retrasada 47 muestras, bit a bit.
- Curvas estáticas (cada etapa sola y en serie, 3 ratios): error 0,0000 dB frente a la fórmula.
- Etapa 1: tras una ráfaga de 50 ms recupera el 90 % en 426 ms; tras 8 s, en 2108 ms. 500 ms después de la ráfaga larga: −3,505 dB (modelo −3,438 dB). Tras 1 s y 8 s la recuperación es casi igual (el seguidor lento ya está cargado).
- Etapa 2: ataque 63 % en 1,979 ms (ajuste 2 ms); release de −20 a −20/e dB en 100,00 ms (ajuste 100 ms).
- Warm a −6 dBFS: H2 −27,0 dBc, H3 −35,1 dBc. Iron: H3 −34,1 dBc, sin pares. DC < −183 dBFS, alias con 15 kHz −132 dBc, ganancia en señal pequeña 0,0002 dB.
- M/S: el Side bajo un Mid fuerte no cambia (−0,0000 dB); con Link baja 18,11 dB.
- Mix 0 = entrada retrasada exacta; salida idéntica con bloques de 512, 37 y 1 muestras.
- CPU a 48 kHz: 2,4 % (Clean) y 4,7 % (Warm) de un núcleo. ASan/UBSan limpio. pluginval nivel 10 OK.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
