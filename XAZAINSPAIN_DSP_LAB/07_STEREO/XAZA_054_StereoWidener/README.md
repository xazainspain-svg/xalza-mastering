# XAZA Stereo Widener 1.4.0 (catálogo 054)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XWd1

Ensanchador estéreo compatible con mono: crea señal de lado a partir de una copia decorrelacionada del centro, limitada a una banda (Low Cut / High Cut). La suma mono L+R es la de la entrada por construcción. Latencia 0.

## Botón WIDE, STILL MONO-SAFE
Ensancha hasta un ancho sano sin cambiar la suma en mono. Pulsa el botón, dale al play y espera 6 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Amount** (0–100 %): nivel del lado generado respecto al centro. **Mode**: Haas (copia retrasada, **Haas Delay** 3–30 ms) o Diffuse (red de 4 pasa-todo, **Diffuse Size** 50–200 %). Cambio de modo con fundido de 20 ms.
- **Low Cut** (20–1000 Hz; por debajo no se ensancha), **High Cut** (2–20 kHz). **Width** (0–200 %): lado ya existente. **Output**. Bypass con fundido. 9 presets.
- Vista: vectorscopio de la salida y correlación de entrada y salida.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Suma mono: error máximo 7,5e-8 del pico (−142,5 dB) con cualquier Amount, modo y Width. Amount 0 y Width 100 %: salida = entrada bit a bit.
- Correlación de ruido mono: 0,90 / 0,66 / 0,37 / 0,10 con Amount 25 / 50 / 75 / 100 % (Haas; Diffuse ±0,002), igual a la teoría (1 − a²ρ)/(1 + a²ρ).
- Low Cut 300 Hz al 100 %: lado/centro −70 dB a 40 Hz y −46 dB a 80 Hz.
- Cada canal por separado sube de nivel en la banda ensanchada (+1 dB a 50 %, +3 dB a 100 % con ruido blanco), porque se suma señal decorrelacionada; L+R no cambia.
- CPU: 0,18 % de un núcleo a 48 kHz. pluginval nivel 10 OK.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
