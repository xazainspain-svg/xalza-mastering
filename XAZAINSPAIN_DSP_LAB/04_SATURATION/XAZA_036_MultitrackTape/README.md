# XAZA Multitrack Tape 1.3.0 (catálogo 036)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XMk1

Etapa de magnetófono multipista: tres velocidades (7,5 / 15 / 30 ips), dos normas de ecualización (NAB / CCIR) que fijan dónde se enfatizan los agudos al grabar (y por tanto cuándo saturan), nivel de calibración (+0…+9 dB: cinta más caliente = menos margen), realce de graves con su valle posterior y pérdida de agudos según la velocidad. Ganancia de pequeña señal 1. Sobremuestreo 8x (4x a 96 kHz, 2x a 192 kHz) con ADAA. Sin ruido ni wow/flutter. Diseño propio: no se copia código, circuito, aspecto, marca ni presets de ningún producto.

## Botón LINE UP THE MACHINE
Alinea el nivel de grabación como en un estudio. Pulsa el botón, dale al play y espera 6 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Input** −12…+18 dB. **Speed** 7,5 / 15 / 30 ips. **EQ Standard** NAB / CCIR. **Calibration** +0 / +3 / +6 / +9 dB (se suma a Input).
- **Mix** 0–100 % sobre la entrada alineada. **Output** ±12 dB. Bypass con fundido y latencia compensada. 8 presets.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Mix 0: salida = entrada retrasada 63 muestras (@48 kHz), bit a bit.
- Respuesta a −70 dBFS = bump × valle × paso bajo previstos en las 6 combinaciones velocidad/norma, ≤ 0,0053 dB.
- Calibración +3 dB = Input +3 dB (H3 idéntico, comprobación de coherencia).
- Preénfasis (15 ips NAB, input +6, −12 dBFS): H3 a 5 kHz −25,8 dBc frente a −34,1 a 300 Hz.
- H3 a 1 kHz −12 dBFS: −72,1 → −18,0 dBc (Input −12 → +18); a −60 dBFS con +18: −108,1 dBc.
- Alias 15 kHz a −3 dBFS (30 ips): −128,2 / −102,8 / −74,8 dBc con Input +6 / +12 / +18.
- Bloques de cualquier tamaño: salida idéntica. CPU 5,7 % de un núcleo @48 kHz. ASan/UBSan limpio. pluginval nivel 10: 4/4 SUCCESS.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
