# XAZA Bass Stereo 1.3.0 (catálogo 053)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XBs1

Ancho estéreo por bandas de frecuencia, pensado para los graves: tres cortes Linkwitz-Riley de 4.º orden y cuatro bandas (1, 2, 3 y «Above»), cada una con su ancho de 0 % (mono) a 200 % (lado al doble). El centro (Mid) nunca cambia de nivel. Latencia 0.

## Botón MONO-SAFE BASS
Comprueba qué pierde el bajo en mono y estrecha solo lo necesario. Pulsa el botón, dale al play y espera 8 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Crossover 1 / 2 / 3** (20–250 / 40–600 / 80–2000 Hz; se mantienen en orden y a ≥ 1/3 de octava).
- **Band 1 / 2 / 3 / Above** (0–200 %). **Listen**: Stereo o Side only (para comprobar que los graves quedan mono). **Output**. Bypass con fundido de 20 ms. 9 presets.
- Vista: ancho por banda, correlación medida (−1…+1) y nivel lado/centro de cada banda.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Todas las bandas al 100 %: magnitud plana en Mid y Side, desviación 0,00000 dB de 20 Hz a 15 kHz (fase: la del pasa-todo del divisor).
- Banda 1 al 0 % con corte en 80 Hz: lado −48,2 dB a 20 Hz, −24,6 a 40, −6,0 a 80, −0,03 a 320 Hz; Mid sin cambios (0,0000 dB).
- 200 % → +5,89 dB a 25 Hz; 50 % → −5,92 dB en el centro de su banda; bandas independientes.
- Medidores: correlación +1,000 (mono), −1,000 (fase opuesta), 0,600 con lado −6 dB (teórico 0,6).
- CPU: 0,39 % de un núcleo a 48 kHz. pluginval nivel 10 OK.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
