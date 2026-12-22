# XAZA Air Exciter 1.3.0 (catálogo 075)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XAx1

Realce de agudos («aire») que se retira solo en los pasajes fuertes y brillantes, más un generador opcional de armónicos a partir del contenido por encima de 3 kHz. Diseño propio, inspiración solo funcional (excitador de altas frecuencias). Latencia 0, fase mínima.

## Botón SHINE, NOT HISS
Da brillo hasta justo antes de que las eses siseen. Pulsa el botón, dale al play y espera 8 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Mid Air** (0…12 dB) a **Freq** 2–8 kHz: pasa-banda en paralelo (Q 0,7) con pico de 0 dB → ganancia exacta en su frecuencia.
- **High Air** (0…12 dB) a **Freq** 6–20 kHz: pasa-altos de 1.er orden en paralelo = estantería alta de 1.er orden (tiende a la ganancia arriba).
- **Sensitivity** (−60…0 dBFS): nivel RMS de la banda alta (> 4 kHz) donde el realce empieza a retirarse. **Smooth** (0–100 %): fracción retirada, alcanzada 12 dB por encima (ataque 1 ms, recuperación 60 ms).
- **Harmonics** (0–100 %): curva tanh asimétrica (pares e impares) sobre la banda > 3 kHz; solo se suma la distorsión, filtrada otra vez a 3 kHz.
- **Mix**, **Output**, Bypass con fundido de 20 ms. 9 presets.
- Vista: realce aplicado ahora (verde) y realce ajustado sin retirada (discontinua); medidor de nivel de banda frente a la sensibilidad.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Curva medida con senos = fórmula |1 + aM·BP + aH·HP|: desviación máxima 0,0000 dB (3 ajustes × 7 frecuencias). Nunca baja de 0 dB (mínimo +0,000000 dB en 20 Hz–22 kHz).
- Retirada dinámica: ganancia a 10 kHz frente a la ley estática, error ≤ 0,005 dB (6 niveles de −50 a −12 dBFS).
- Harmonics 0: 2.º armónico −200 dB (lineal exacto). 50 → 100 %: +6,02 dB. 200 Hz no genera armónicos (−144,5 dB).
- Todo a 0: salida = entrada bit a bit; Mix 0 exacto; bloques 480 vs 37 idénticos.
- CPU: 0,71 % de un núcleo a 48 kHz (Harmonics 50 %). pluginval nivel 10 OK (proceso aparte y en proceso). ASan/UBSan limpio.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
