# XAZA Mid Side 1.3.0 (catálogo 055)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XMd1

Procesador Mid/Side con latencia 0: ganancia de Mid y Side, anchura, graves en mono, balance, escucha M/S, ruteo y medidores de imagen estéreo.

## Botón FIX THE STEREO
Detecta fase invertida y desequilibrio entre canales y lo corrige. Pulsa el botón, dale al play y espera 8 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Mid / Side** (−24 … +12 dB): ganancia de M = (L+R)/2 y S = (L−R)/2.
- **Width** (0–200 %): escala el Side (0 % = mono, 200 % = Side +6,02 dB).
- **Mono Bass** + frecuencia (20–500 Hz): quita el Side por debajo del corte (Linkwitz-Riley de 4.º orden, −6 dB en el corte). El Mid pasa por el pasa-todo equivalente, así que por encima del corte Mid y Side mantienen la misma fase y la imagen no cambia.
- **Balance** (−100 … +100): centro a 0 dB en ambos lados; el lado contrario baja hasta silencio.
- **Listen**: Stereo / Mid / Side (Mid o Side por los dos altavoces).
- **Routing**: Swap L/R, Invert L, Invert R, entrada M/S (para material ya codificado), salida M/S.
- **Output** (−24 … +12 dB) y Bypass con fundido de 20 ms.
- 8 presets de fábrica (menú Presets).

Todos los cambios se hacen con rampas de 20 ms (sin clics). Con todo en neutro la señal pasa **sin tocar, bit a bit**.

## Medidores
Goniómetro (M arriba, S a los lados), correlación de entrada y salida, RMS de Mid y Side, relación S/M, suma mono frente a estéreo (0 dB = canales iguales, −3 dB = no correlados, muy bajo = fase invertida) y balance de energía.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Neutro: salida idéntica a la entrada; con procesado forzado, error 0 en las pruebas.
- Mid −12 / Side +6 dB: −12,0000 / +6,0000 dB; fuga entre componentes ≤ −159 dBFS.
- Mono Bass 120 Hz: Side a 40 Hz −38,28 dB (teoría LR4: −38,2), Mid sin cambio de nivel (desviación máx. 0,0002 dB de 10 Hz a 20 kHz), Side a 2 kHz −0,0001 dB.
- CPU: 0,10 % de un núcleo a 48 kHz con todo activo.
- pluginval nivel 10 OK.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
