# XAZA Bucket Delay 1.4.0 (catálogo 073)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XBd1

Delay modulado de estilo analógico: el ancho de banda de las repeticiones depende del tiempo de retardo, como en una línea analógica con reloj (más tiempo = más oscuro). Diseño propio; inspiración solo funcional (catálogo 073: delay analógico/modulado). No se copia código, curvas, aspecto, marca ni presets de ningún producto.

## Botón ECHO IN THE GAPS
Busca el tiempo de eco que cae en los huecos de la voz. Pulsa el botón, dale al play y espera 10 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Mode** Single / Dual / Ping-Pong. **Line** Short 2048 / Medium 4096 / Long 8192 etapas virtuales: corte = 0,2·N / T (p. ej. 4096 a 300 ms → 2,73 kHz), filtro Butterworth de 4.º orden a la entrada y a la salida de cada pasada.
- **Time L/R** 10–2000 ms o **Sync** (17 valores de nota desde el tempo del host); los cambios de tiempo se deslizan (120 ms) y el ancho de banda les sigue.
- **Feedback** 0–120 % (por encima de 100 % lo sujeta la curva), **Low Cut** en el bucle, **Drive** (0 = lineal; tanh con anti-aliasing ADAA).
- **Mod Rate** 0,1–10 Hz y **Mod Depth** 0–50 cents (desviación de tono pico; L seno, R coseno), **Width**, **Mix**, **Output**, bypass. 8 presets.
- Pantallas: patrón de repeticiones en la banda útil y tono de las repeticiones 1/2/4/8 con el ancho de banda de la línea.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Primer eco = entrada retrasada T a través del filtro del modelo: error máximo 1,1e-8 (líneas 2048/8192, 40/300/1200 ms).
- Línea 4096 a 100/300/900 ms: −6,02 dB en f_c = 8192 / 2731 / 910 Hz, igual a la previsión.
- Feedback 50 %: error entre repeticiones 0,0000 dB. Ping-pong: el segundo canal queda en silencio exacto en cada eco alterno.
- Modulación 5 / 25 cents a 1 Hz: +5,08/−5,06 y +25,26/−25,73 cents medidos.
- Feedback 120 % con ruido a fondo de escala 10 s: finito, pico 5,54 (drive 0) y 0,21 (drive 100 %). Mix 0 exacto; bloques 480/37 idénticos. Latencia 0. CPU ≈ 0,6 % (lineal) y 1,1 % (drive) @48 kHz.

## Limitaciones
- El cambio del filtro al deslizar el tiempo se actualiza cada 32 muestras (umbral 0,2 %); no medido con barridos de tiempo rápidos.
- Fórmula de ancho de banda, etapas y tiempos = HIPÓTESIS de diseño propio (no se modela ningún chip). Probado con señales sintéticas (NO VERIFICADO en DAW ni a oído).

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
