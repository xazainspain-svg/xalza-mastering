# XAZA Spectrum Analyzer 1.4.0 (catálogo 059)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XSa1

Analizador FFT de espectro. El audio pasa sin tocar (salida = entrada bit a bit, latencia 0). El análisis corre en el hilo de la interfaz con las muestras que copia el hilo de audio, así que solo consume CPU con la ventana abierta.

## Botón NAME WHAT I SEE
Pone nombre y nota a lo que se ve en el espectro. Pulsa el botón, dale al play y espera 10 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **FFT Size** 4096 / 8192 / 16384 / 32768 (ventana Hann, salto N/4). **Average** 0–3000 ms (exponencial). **Smoothing** Off, 1/24, 1/12, 1/6, 1/3, 1 octava (media de potencia). **Slope** 0–6 dB/oct alrededor de 1 kHz. **Channel** Mid, Side, Left, Right, Max L/R. **Range** 60 / 90 / 120 dB.
- **Peak Hold** (máximo de la curva promediada), **Long-Term** (media de potencia de todos los frames desde el último reset), **Freeze**, reset de pico (o doble clic) y de largo plazo. 8 presets.
- Lectura con el ratón: pico más cercano con frecuencia, nota y nivel de seno (interpolación de dos bins para Hann).

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Seno de amplitud 0,5 (−6,02 dBFS) en o entre bins, 4096–32768: la lectura da −6,021 dB y la frecuencia exacta (error < 0,1 bin). El bin máximo sin corregir cae hasta −6,79 dB (scalloping de Hann).
- Ruido rosa ideal con Slope 3 dB/oct, 1/3 oct, curva de largo plazo: plano ±0,13 dB de 50 Hz a 15 kHz (dispersión 0,21–0,26 dB).
- Average 500 ms: caída de −4,262 dB en 23 frames, igual a la teoría. El resultado no depende del tamaño de bloque (diferencia 0 dB).
- CPU: audio 0,016 % de un núcleo a 48 kHz; análisis + dibujo de la curva a 30 fps 0,36–0,55 % (según FFT). pluginval nivel 10 OK.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
