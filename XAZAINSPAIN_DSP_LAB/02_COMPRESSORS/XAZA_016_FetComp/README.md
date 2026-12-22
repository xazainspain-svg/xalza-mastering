# XAZA FET Comp 1.3.0 (catálogo 016)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XFc1

Compresor rápido de carácter: se empuja la señal con Input contra un umbral fijo (−20 dBFS). Diseño propio: no se modela ningún circuito. Latencia 47 muestras (constante, comunicada al host).

## Botón KEEP THE SNAP
Aprieta el cuerpo de la batería y deja pasar el primer instante de cada golpe. Pulsa el botón, dale al play y espera 6 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Input** 0 … +36 dB (más Input = más compresión). **Output** −24 … +24 dB.
- **Ratio** 4 / 8 / 12 / 20 :1 (rodilla 6 dB) o **All**: ratio 20 con rodilla de 12 dB y sobrecompresión (por encima del umbral la salida baja: −0,15 dB por dB).
- **Attack** 20 … 800 µs. **Release** 50 … 1100 ms (continuos).
- **Color** 0 … 100 %: saturación de armónicos impares (tanh) tras el compresor, sobremuestreo 4x con ADAA. 0 = camino limpio, sin saturación.
- **Mix** (paralelo alineado en latencia). Bypass con fundido. 8 presets.
- Vista: curva estática con el punto del detector, historial de reducción (0–30 dB) y aguja (integración 300 ms).

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Por debajo de la rodilla y con Color 0: la salida es la entrada retrasada 47 muestras, bit a bit.
- Curvas estáticas: error 0,0000 dB frente a la fórmula en las 5 posiciones; pendiente 0,25 / 0,125 / 0,0833 / 0,05 y −0,15 (All).
- Ataque 20 / 200 / 800 µs: 1 / 10 / 39 muestras a 48 kHz (teoría 0,96 / 9,6 / 38,4). Release 50 / 300 / 1100 ms con error 0,02 ms.
- Color 100 % a −24 dBFS, 1 kHz: THD −45,7 dB (H3). Alias con 15 kHz: −147 dBc. Ganancia en señal pequeña 0,0003 dB. Respuesta del camino de color 20 Hz–20 kHz: ±0,011 dB.
- CPU a 48 kHz: 1,2 % (Color 0) y 3,9 % (Color activo) de un núcleo. pluginval nivel 10 OK.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
