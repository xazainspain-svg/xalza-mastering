# XAZA Monitor Calibrator 1.3.0 (catálogo 060)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XCa1

Corrección de monitores o auriculares a partir de una medición de respuesta en frecuencia. Diseño propio, inspiración solo funcional (catálogo 060): no se copia código, aspecto, marca, curvas ni perfiles de ningún producto. **No mide**: lee una medición hecha con el software de medida del usuario (archivo de texto "Hz dB" por línea).

## Botón MEASURE MY ROOM
Mide tu sala con un micrófono y carga la corrección de tus altavoces. Pulsa el botón, dale al play y espera 12 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **LOAD MEASUREMENT / CLEAR**: archivo .txt/.csv/.frd/.dat (hasta 4096 puntos; líneas sin dos números se ignoran). Se guarda en el estado del plugin.
- **Amount** 0–100 %, **Max Boost** 0–12 dB (por defecto 6: no rellenar cancelaciones), **Max Cut** 0–24 dB, **Tilt** −1,5…+1,5 dB/oct alrededor de 1 kHz (objetivo).
- **Low / High Limit**: sin corrección fuera del rango (fundido de 1/3 de octava). **Smoothing** 1/3, 1/6, 1/12, 1/24 oct.
- **Phase**: Minimum (latencia 256 muestras) o Linear (sin cambio de fase, 2304 @48 kHz).
- **Safe Gain**: baja toda la curva lo que suba el mayor realce (la corrección nunca añade nivel). **Correction** on/off. Bypass con fundido y latencia compensada. 8 presets.
- Pantalla: medida (suavizada, normalizada a la media 200 Hz–2 kHz), objetivo, corrección y resultado previsto.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Sin medición: salida = entrada retardada exacta (error 0) en los dos modos de fase.
- Sala sintética (+8 dB a 80 Hz, −5 dB a 3 kHz): medida + corrección plana ±0,04 dB (fase mínima) / ±0,10 dB (lineal) de 40 Hz a 16 kHz.
- Hueco de −15 dB con Max Boost 6: realce 6,00 dB. Safe Gain: máximo 0,02 dB. Tilt −1 dB/oct: +3,01 dB a 125 Hz, −3,00 dB a 8 kHz.
- CPU 0,77 % de un núcleo @48 kHz (FIR 4096, convolución particionada).

## Limitaciones
- Una corrección es válida solo en el punto de escucha medido (INFERIDO, física de salas). Los realces grandes en huecos de cancelación gastan nivel sin arreglarlos: por eso Max Boost.
- No incluye perfiles de auriculares ni curvas objetivo de terceros.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
