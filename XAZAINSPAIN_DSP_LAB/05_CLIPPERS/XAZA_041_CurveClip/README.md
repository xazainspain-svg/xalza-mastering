# XAZA Curve Clip 1.3.0 (catálogo 041)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XCv1

Clipper con cuatro curvas (Hard, Cubic, Tanh, Algebraic), calidad de sobremuestreo elegible (4x / 8x / 16x a 44,1–48 kHz) con la misma latencia en las tres, escucha Delta (solo lo que se recorta) y Gain Match (compara el recorte al mismo nivel). ADAA con antiderivadas exactas. Diseño propio, inspiración solo funcional (catálogo 041): no se copia código, aspecto, marca ni presets de ningún producto.

## Botón BEST CURVE FOR THIS
Prueba las cuatro curvas a igual volumen y deja la más limpia. Pulsa el botón, dale al play y espera 6 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Input** 0–24 dB. **Ceiling** −12…0 dBFS. **Curve** Hard / Cubic / Tanh / Algebraic. **Quality** Normal 4x / High 8x / Ultra 16x (la mitad a 88,2–96 kHz).
- **Delta** escucha lo eliminado. **Gain Match** divide la salida por la ganancia de entrada. **Output** ±12 dB. Bypass con fundido y latencia compensada. 8 presets.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Latencia 63 muestras @48 kHz en las tres calidades. Bajo el techo (Hard): ganancia = Input ≤ 0,0074 dB; Delta −113,6 dBFS.
- Delta = salida − Input·entrada alineada (error 2,6·10⁻⁸). Gain Match: −40 dBFS con Input +12 → −40,0000 (Hard), −40,0034 dBFS (Tanh).
- 1 kHz 0 dBFS +18 contra techo −6: pico de muestra −5,14 (Hard), −5,32 (Cubic), −5,78 (Tanh), −5,93 dBFS (Algebraic) por el filtro de decimación.
- Alias 15 kHz −6 dBFS, Hard +12: 4x −75,5, 8x −81,6, 16x −118,3 dBc.
- CPU @48 kHz: 4x 2,7 %, 8x 4,9 %, 16x 10,2 % de un núcleo. Bloques de cualquier tamaño: salida idéntica. ASan/UBSan limpio. pluginval nivel 10: 4/4 SUCCESS.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
