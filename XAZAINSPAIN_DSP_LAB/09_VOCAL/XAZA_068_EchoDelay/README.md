# XAZA Echo Delay 1.4.0 (catálogo 068)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XEd1

Delay de eco con carácter: modos Single, Dual y Ping-Pong, sincronía con el tempo del host, bucle de realimentación con cortes de graves/agudos, cuatro caracteres (Clean, Tape, Analog, Lo-Fi), wow y flutter especificados como desviación de tono, deslizamiento de tiempo tipo cabezal y ducking. Diseño propio; inspiración solo funcional (catálogo 068): no se copia código, curvas, aspecto, marca, nombres de modo ni presets de ningún producto.

## Botón LOCK TO THE GROOVE
Encuentra el tempo y coloca los ecos en él. Pulsa el botón, dale al play y espera 10 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Mode**, **Character**, **Sync** + **Note L/R** (1/64 … 1/1, tresillos y con puntillo) o **Time L/R** libres 1–4000 ms.
- **Feedback** (0–100 %, ganancia del bucle en medios), **Low Cut**, **High Cut** (20 kHz = off), **Drive** (no actúa en Clean).
- **Wow** (0,55 Hz, hasta ±0,5 % de tono), **Flutter** (6,5 Hz, hasta ±0,15 %), **Ducking** (hasta −24 dB con entrada a 0 dBFS), **Width**, **Mix** (0 % = entrada sin tocar), **Output**, bypass. 8 presets.
- Gráficos: patrón de ecos previsto (nivel de cada repetición a 1 kHz, L/R) y tono de las repeticiones 1, 2, 4 y 8.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Tiempo de eco exacto a la muestra (1, 125, 500, 1999 ms; 120 BPM 1/8 con puntillo = 375,000 ms); Dual L/R exactos.
- Feedback 0,25/0,5/0,9: relación entre repeticiones con error ≤ 0,0001 dB (Clean).
- Ping-Pong: separación de canales > 290 dB (cero digital); 2.º eco / 1.º = −6,02 dB a feedback 0,5.
- Filtros del bucle: repetición 3 a 100 Hz / 1 kHz / 8 kHz = previsión ±0,07 dB en Clean, Tape y Lo-Fi.
- Wow 0,5/1,0: desviación medida ±0,260/±0,521 % (ajuste 0,25/0,50 %; +4 %).
- Ducking 50 %: −11,87 dB (previsto −12). Mix 0 exacto; bloques 480/37 idénticos. Latencia 0. CPU 0,9–1,1 % @48 kHz.
- Feedback 100 % + Drive máx. con ruido a fondo de escala 20 s: estable (Tape/Analog/Lo-Fi pico ≈ 0,09; Clean limitado por techo suave, pico 4,25).

## Limitaciones
- Drive conserva el nivel de señales pequeñas: el punto de saturación baja a −24·Drive dBFS, así que repeticiones fuertes salen más comprimidas (no más altas).
- Clean es transparente hasta ±2 (+6 dBFS) con techo suave en ±4: con feedback 100 % puede autooscilar hasta ese techo.
- Las curvas de carácter y anchos de banda son HIPÓTESIS de diseño propio. Probado con señales sintéticas (NO VERIFICADO en DAW ni a oído).

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
