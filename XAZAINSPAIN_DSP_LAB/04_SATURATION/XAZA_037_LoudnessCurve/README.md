# XAZA Loudness Curve 1.4.0 (catálogo 037)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XLc1

Realce de densidad y sonoridad por curva de transferencia acotada: sube los niveles bajos y medios mientras el fondo de escala sigue en fondo de escala (la curva llega a ±1 con pendiente cero). Effect mezcla la curva con la señal sin tocar; Curve pasa de una cúbica suave a una quíntica con más empuje. Opción de recorte a 0 dBFS a la salida de la etapa. Sobremuestreo 8x (4x a 96 kHz, 2x a 192 kHz) con ADAA. Diseño propio: no se copia código, circuito, aspecto, marca ni presets de ningún producto.

## Botón LOUDER, SAME PEAK
Sube la sonoridad sin subir el pico. Pulsa el botón, dale al play y espera 6 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Input** −6…+12 dB. **Effect** 0–100 %. **Curve** 0–100 % (cúbica → quíntica). **Clip 0 dBFS** On/Off. **Output** −12…+6 dB. Bypass con fundido y latencia compensada. 8 presets.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Effect 0 e Input 0: salida = entrada retrasada 63 muestras (@48 kHz), bit a bit.
- Curva monótona, |f| ≤ 1 en |x| ≤ 1, antiderivada exacta (error 6·10⁻¹¹).
- Ganancia de pequeña señal = 1 + e·(0,5 + 0,375·c) a ≤ 0,0001 dB (hasta +5,46 dB con Effect y Curve al 100 %).
- Con Effect/Curve 100 %: fundamental +5,46 dB a −40 dBFS, +4,37 a −6, +1,38 a 0 dBFS (la ganancia baja al acercarse al fondo de escala).
- Input +6 con dos tonos de pico 1,2: pico de salida 1,000000 con Clip On; 1,0385 (+0,33 dBFS) con Clip Off (rizado del filtro de sobremuestreo).
- Alias 15 kHz a −3 dBFS: −138,6 dBc (Input 0); −117,3 (+6); −100,8 (+12).
- Bloques de cualquier tamaño: salida idéntica. CPU 2,9 % de un núcleo @48 kHz. ASan/UBSan limpio. pluginval nivel 10: 4/4 SUCCESS.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
