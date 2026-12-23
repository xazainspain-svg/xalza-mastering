# XAZA Parallel EQ 1.4.0 (catálogo 007)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XPa1

EQ de mastering de 4 bandas conectadas en paralelo, como en una red pasiva: cada banda filtra la entrada y se suma, así que las bandas vecinas se influyen entre sí (dos realces cercanos no se suman como en serie; un realce y un corte en la misma zona se compensan en parte; las estanterías con Q alto tienen joroba y valle). Filtros paso alto y paso bajo de 12 dB/oct. Fase mínima, latencia 0. Diseño propio: no se copia código, aspecto, marca ni presets de ningún producto.

## Botón FILL THE HOLES
Rellena en paralelo las zonas vacías del sonido. Pulsa el botón, dale al play y espera 8 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- Por banda: **On**, **Type** (Bell, Low Shelf, High Shelf), **Gain** ±20 dB, **Freq** 10 Hz–20 kHz, **Q** 0,2–10.
- **High-Pass** (10 Hz–1 kHz) y **Low-Pass** (2–40 kHz), 12 dB/oct, cada uno con interruptor. **Output** ±20 dB. Bypass con fundido. 8 presets.
- La curva verde es la respuesta real de la red; las líneas finas, cada banda sola.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Todo a 0 dB y filtros apagados: salida = entrada bit a bit.
- Una banda sola: campana exacta en f (−18 / −6 / +3 / +12 → error 0,0000 dB); estantería grave exacta en DC y aguda en Nyquist.
- Interacción: dos campanas +6 dB a 800 Hz y 1,6 kHz dan +7,32 dB entre ambas (en serie serían +9,49 dB).
- Estantería grave +6 dB a 100 Hz: valle tras el codo de −0,96 dB (Q 0,5), −1,54 (Q 0,7), −3,03 (Q 1,2), −5,30 dB (Q 2); joroba de +8,44 dB con Q 2.
- Señal procesada frente a la curva diseñada (4 bandas + filtros): 0,00000 dB. 40 ajustes aleatorios: estables (respuesta al impulso por debajo de −240 dBFS tras 1,9 s).
- Paso alto y bajo: −3,010 dB en f, 12,03 dB/oct. Bloques de cualquier tamaño: salida idéntica. Cambio brusco de +18 dB: paso máximo de envolvente 0,79 dB por ms.
- CPU a 48 kHz: 0,11–0,18 % de un núcleo. ASan/UBSan limpio. pluginval nivel 10: 4/4 SUCCESS.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
