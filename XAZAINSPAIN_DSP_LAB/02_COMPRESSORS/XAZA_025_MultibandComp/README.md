# XAZA Multiband Comp 1.3.0 (catálogo 025)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XMc1

Compresor multibanda de 2–4 bandas con cruces Linkwitz-Riley de 4.º orden (suma plana), latencia 0.

## Botón SET EVERY BAND
Ajusta de una vez los umbrales y ganancias de todas las bandas. Pulsa el botón, dale al play y espera 8 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Bandas** 2/3/4 y cruces arrastrables en la pantalla (20 Hz – 20 kHz, separación mínima 1/3 de octava, cambios suavizados).
- Por banda: **On**, **Solo**, **Threshold** (−60 … 0 dB), **Ratio** (1–20:1), **Attack** (0,1–200 ms), **Release** (5–2000 ms), **Makeup** (−12 … +24 dB). Curva estática dibujada con la misma función que el DSP y punto con el nivel actual de la banda.
- Global: **Knee** (0–24 dB), **Detector** pico↔RMS, **Link** estéreo, modo **Stereo / Mid-Side**, **Mix** (paralelo, alineado en fase), **Delta** (escuchar lo que se quita), **Output**, Bypass con fundido de 20 ms.
- Medidores de reducción de ganancia por banda y picos de entrada/salida. 9 presets de fábrica.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Sin compresión: salida = suma del divisor (pasa-todo), desviación de módulo 0,0000 dB de 40 Hz a 15 kHz (2, 3 y 4 bandas).
- Curva estática medida frente a la teórica: diferencia máx. 0,15 dB (ratio 10:1, detector de pico, umbral −24 dB).
- Aislamiento: comprimir la banda 3 a −60 dB / 20:1 cambia un tono de la banda 1 en 0,0000 dB.
- Modo M/S: un Side bajo no baja por un Mid fuerte (−0,000 dB frente a −12,39 dB en estéreo enlazado).
- CPU a 48 kHz: 0,71 / 1,25 / 1,80 % de un núcleo con 2 / 3 / 4 bandas.
- pluginval nivel 10 OK.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
