# XAZA Twin Drive 1.4.0 (catálogo 032)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XTd1

Dos generadores de armónicos en paralelo para buses de mezcla y mastering: uno produce solo armónicos pares, el otro solo impares, cada uno con su drive, su cantidad y su foco de frecuencia. La señal seca nunca se deforma: solo se le suman los residuos generados. Sobremuestreo 8x (4x a 96 kHz, 2x a 192 kHz) con ADAA. Diseño propio: no se copia código, circuito, aspecto, marca ni presets de ningún producto.

## Botón EVEN OR ODD?
Escucha si conviene armónico par o impar y pone la cantidad justa. Pulsa el botón, dale al play y espera 6 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Even Drive** −12…+24 dB, **Even Amount** 0–100 %, **Even Focus** Low / Full / High.
- **Odd Drive** −12…+24 dB, **Odd Amount** 0–100 %, **Odd Focus** Low / Full / High.
- Focus: Low = paso bajo 1 kHz, High = paso alto 2 kHz, solo en la entrada del generador. **Output** ±12 dB. Bypass con fundido y latencia compensada. 8 presets.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Cantidades a 0: salida = entrada retrasada 63 muestras (@48 kHz), bit a bit.
- Pureza (+12 dB, −6 dBFS): par H2 −10,4 dBc con impares −157 dBc; impar H3 −15,5 dBc con pares −218 dBc.
- Pequeña señal (−40 dBFS): H2 y H3 = fórmula a ≤ 0,003 dB (por encima de −100 dBc).
- Foco: tono de 6 kHz con Low −76 dBc (Full −13,7); tono de 150 Hz con High −102 dBc.
- DC del generador par eliminado (−177 dBFS). Alias 15 kHz a −3 dBFS: −126,8 / −119,8 / −76,8 dBc con drives +6 / +12 / +24.
- Bloques de cualquier tamaño: salida idéntica. CPU 12,3 % de un núcleo @48 kHz (ambos generadores). ASan/UBSan limpio. pluginval nivel 10: 4/4 SUCCESS.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
