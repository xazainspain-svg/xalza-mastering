# XAZA Character Comp 1.3.0 (catálogo 018)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XCc1

Compresor de carácter: juego de ratios desde 1:1 (solo armónicos) hasta Nuke, modos de armónicos y énfasis del detector. Diseño propio: no se modela ningún circuito. Latencia 47 muestras (constante, comunicada al host).

## Botón CRUSH IN PARALLEL
Aplasta una copia y mezcla la cantidad justa para dar cuerpo entre golpes. Pulsa el botón, dale al play y espera 6 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Input** 0 … +30 dB contra un umbral fijo (−18 dBFS). **Output** −24 … +24 dB.
- **Ratio** 1:1 (sin compresión), 2, 3, 4, 6 (rodilla 8 dB), 10, 20 (rodilla 4 dB) y **Nuke** (∞, rodilla dura).
- **Attack** 0,05 … 30 ms. **Release** 50 ms … 3,6 s.
- **Harmonics**: Clean, 2nd (sobre todo pares) o 3rd (impares). Sobremuestreo 4x con ADAA, DC eliminado, cambio con fundido.
- **Detector**: Normal, HP (los graves comprimen menos) o Band (+6 dB a 6,5 kHz: la sibilancia comprime más).
- **Mix** (paralelo alineado en latencia). Bypass con fundido. 8 presets.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Clean por debajo del umbral: salida = entrada retrasada 47 muestras, bit a bit.
- Curvas estáticas de los 8 ratios: error 0,0000 dB frente a la fórmula; pendiente 1/R exacta (Nuke 0,0000).
- Ataque 0,05 / 1 / 30 ms y release 50 / 1000 / 3600 ms: dentro de 1 muestra / 0,01 ms.
- Detector HP: 60 Hz comprime 8,4 dB menos. Band: 6,5 kHz comprime 5,3 dB más.
- 2nd a −12 dBFS: H2 −27,1 dBc, H3 −39,3 dBc. 3rd: H3 −37,8 dBc, sin pares. DC < −188 dBFS. Alias con 15 kHz: −133 dBc. Ganancia en señal pequeña 0,0001 dB.
- Cambio 2nd → 3rd sin salto (paso máximo 0,0331 frente a 0,0327 del seno solo).
- CPU a 48 kHz: 1,2 % (Clean) y 4,3 % (armónicos) de un núcleo. pluginval nivel 10 OK.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
