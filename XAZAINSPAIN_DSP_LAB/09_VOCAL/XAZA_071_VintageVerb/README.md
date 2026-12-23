# XAZA Vintage Verb 1.4.0 (catálogo 071)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XVv1

Reverb digital de estudio con carácter de las primeras unidades: anillo de cuatro etapas con decaimiento separado de graves y medios, corte de agudos en el bucle, modulación, y "convertidor" con límite de banda pronunciado y reducción opcional de palabra (16 o 12 bits). Programas Large Hall, Medium Hall, Plate, Room y Chamber. Diseño propio; inspiración solo funcional (catálogo 071): no se copia código, programas, afinaciones, aspecto, marca ni presets de ningún producto.

## Botón BIG HALL, NO MUD
Mantiene el tamaño de la sala y acorta solo los graves que embarran. Pulsa el botón, dale al play y espera 8 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Program**, **Bits** (Off / 16 / 12, redondeo sin dither), **Predelay** 0–300 ms, **Diffusion**, **Depth** (modulación).
- **Mid Decay** y **Bass Decay** (RT60 0,3–20 s cada uno), **Crossover** 100–1500 Hz, **Treble Cut** (paso bajo en el bucle; 20 kHz = off).
- **Bandwidth** (paso bajo Butterworth de 4.º orden en la entrada y en la salida de la reverb, 6–20 kHz), **Width**, **Mix** (0 % = entrada sin tocar), **Output**, bypass. 8 presets.
- Gráficos: RT60 previsto frente a frecuencia y envolventes previstas a 125 Hz / 1 kHz / 8 kHz.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- RT60 a 1 kHz frente a Mid Decay (5 programas × 0,8/2,5/6 s): entre −1,5 % y +5,3 %.
- Bass 4 s / Mid 2 s: 60 Hz 3,93 s (previsto 3,93). Treble Cut 5 kHz: 8 kHz 0,74 s (previsto 0,67).
- Bandwidth 8 kHz: −6,02 dB a 8 kHz y −76,34 dB a 16 kHz frente a Bandwidth off, igual a la previsión de dos pasadas de 4.º orden.
- 12 bits: todas las muestras de la reverb en la rejilla 2^−11 exacta. Mix 0 exacto; Width 0 mono exacto; correlación L/R 0,026; curtosis ≤ 4,22 desde 150 ms; estable con 20 s y controles al máximo (pico 5,93); bloques idénticos. Latencia 0. CPU ≈ 0,8 % @48 kHz.

## Limitaciones
- La reducción de bits es redondeo sin dither (carácter deliberado; añade distorsión de cuantificación con señales bajas).
- Longitudes de los programas = HIPÓTESIS de diseño propio. Probado con señales sintéticas (NO VERIFICADO en DAW ni a oído).

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
