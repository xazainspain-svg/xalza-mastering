# XAZA Vocal Aligner 1.4.0 (catálogo 063)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XVa1

Alinea el timing de una voz doblada (pista donde va el plugin) con una voz guía (sidechain): ataques, finales y huecos del doblaje pasan a coincidir con la guía, sin cambiar la afinación. Diseño propio, inspiración solo funcional (catálogo 063): no se copia código, aspecto, marca ni presets de ningún producto.

## Botón HOW FAR APART ARE THEY?
Mide cuánto se adelanta o retrasa tu toma respecto a la guía y prepara el ajuste. Con la guía en el sidechain: pulsa el botón, dale al play y espera 12 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Uso
1. Insertar en la pista del doblaje y enviar la voz guía al sidechain (**Guide**).
2. **CAPTURE** activado y reproducir la sección en el host (se oye el doblaje sin cambios).
3. **CAPTURE** desactivado: se calcula el mapa de tiempos (curva azul) y el doblaje suena alineado al reproducir.
Las cosas se recalculan solas al cambiar Smoothing o Max Shift; **RE-ALIGN** fuerza el cálculo, **CLEAR TAKE** lo olvida todo.

## Controles
- **Alignment** 0–100 %: cuánto de la corrección se aplica (0 % = doblaje intacto).
- **Smoothing** 5–200 ms: corto = ajustado, largo = natural.
- **Max Shift** 125 / 250 / 500 ms: mayor diferencia corregida; fija la latencia (≈ 0,15 / 0,28 / 0,53 s, compensada por el host).
- **Output**, bypass con fundido y latencia compensada. 8 presets. La toma analizada se guarda en el proyecto (≈ 3,2 kB por segundo de toma).

## Resultados (MEDIDO, Linux x64, voz sintética; detalle en TEST_REPORT.md)
- 10 sílabas desplazadas hasta ±120 ms y estiradas ±20 %: error de ataque 76 ms → 5,4 ms de media (máx. 14 ms); finales 2,6 ms de media (máx. 6 ms).
- Afinación conservada (máx. 8,4 cents, dentro del vibrato de ±15 cents de la señal).
- Tomas idénticas, Alignment 0 % o transporte parado: salida = entrada retardada exacta (−300 dB).
- Retraso constante de 80 ms: retraso residual 0,00 ms. Independiente del tamaño de bloque (diferencia 0).
- CPU ≈ 1 % de un núcleo @48 kHz estéreo; alineación de 3 min en 13 ms.

## Limitaciones
- Solo tiempo (no afinación ni nivel). La toma debe estar en los primeros 20 min de la línea de tiempo del host.
- Sin ARA: hay que reproducir la sección con CAPTURE. Probado con voz sintética (NO VERIFICADO con voces reales).

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
