# XAZA De-Esser 1.3.0 (catálogo 026)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XDs1

De-esser con detector de banda, detección relativa (independiente del nivel) o absoluta, tres topologías y lookahead opcional. Latencia 0 (2 ms con Lookahead, informada al host).

## Botón CATCH ONLY THE S
Encuentra la frecuencia de tus eses y baja solo las eses. Pulsa el botón, dale al play y espera 10 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Mode**: Split (recorta solo la banda), Wide (baja toda la señal mientras hay sibilancia), Shelf (estantería suave de primer orden).
- **Detection**: Relative (banda frente a la señal completa, umbral −30 … 0 dB, mismo resultado a cualquier nivel) o Absolute (dBFS, −60 … 0).
- **Frequency** (2–16 kHz), **Width** (Q 0,5–4), **Threshold**, **Ratio** (1,5–20), **Range** (0–24 dB), **Release** (10–300 ms).
- **Lookahead** 2 ms, **Listen** (banda del detector), **Delta** (lo que se quita), **Output**, Bypass con fundido de 20 ms. 9 presets.
- Vista de 2 s: nivel del detector, umbral y reducción.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Sin sibilancia: salida idéntica a la entrada, bit a bit, en los tres modos (y retrasada exacta con Lookahead).
- Voz sintética con ráfagas de 6–9 kHz, Range 12: Split −4,16 dB en la sibilancia con la voz (< 1 kHz) a −0,003 dB; Wide −4,73 / voz −4,63; Shelf −3,89 / voz −0,024.
- Relative: misma reducción a −30 y −6 dBFS (diferencia 0,000000 dB). Range 6 respetado (−6,000).
- Lookahead: primeros 2 ms de cada ráfaga −3,32 dB frente a −1,48 sin él.
- CPU: 0,41–0,63 % de un núcleo a 48 kHz. pluginval nivel 10 OK.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
