# XAZA Air EQ 1.3.0 (catálogo 009)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XAr1

EQ de mastering de bandas anchas a frecuencias fijas con una banda de "aire": estantería aguda solo de realce, seleccionable de 2,5 a 40 kHz, ajustada a su prototipo analógico hasta Nyquist (sin el aplastamiento de la transformación bilineal cerca de 20 kHz). Fase mínima, latencia 0. Diseño propio: no se copia código, circuito, aspecto, marca ni presets de ningún producto.

## Botón OPEN THE TOP
Abre el aire hasta donde las eses todavía no molestan. Pulsa el botón, dale al play y espera 8 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Bandas**: Sub 10 Hz, 40 Hz, 160 Hz, 650 Hz, 2,5 kHz; campanas Q 0,6, ±10 dB; corte = inverso exacto del realce.
- **Air**: frecuencia 2,5 / 5 / 10 / 15 / 20 / 40 kHz (allí se alcanza la mitad del realce, en dB); ganancia 0 a +15 dB; estantería de 1.er orden.
- **Output** ±12 dB. Bypass con fundido. 8 presets.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Todo a 0: salida = entrada bit a bit.
- Cada banda: ganancia exacta en su frecuencia (±10 / ±4 dB, error < 0,0001 dB).
- Air +10 dB frente al prototipo analógico entre 1 y 20 kHz: diferencia máxima 0,39 dB a 44,1/48 kHz y 0,14 dB a 96 kHz, en las seis frecuencias. Siempre ≥ 0 dB y creciente.
- Señal procesada frente a la curva diseñada: 0,00000 dB. Bloques de cualquier tamaño: salida idéntica. Salto de Air 40 → 2,5 kHz con +15 dB: se desliza (paso máximo 0,61 dB por ms).
- CPU a 48 kHz: 0,13–0,23 % de un núcleo. ASan/UBSan limpio. pluginval nivel 10: 4/4 SUCCESS.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
