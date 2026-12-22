# XAZA Multiband Limiter 1.3.0 (catálogo 046)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XMl1

Limitador de cuatro bandas con lookahead (2 ms) seguido de un limitador de banda completa que mantiene cada muestra de salida en o por debajo del techo. Cada banda tiene umbral y release propios; enlace estéreo común. Diseño propio, inspiración solo funcional (catálogo 046): no se copia código, aspecto, marca ni presets de ningún producto.

## Botón STOP THE BASS PUMPING
Sujeta el bajo en su banda para que no hunda toda la mezcla. Pulsa el botón, dale al play y espera 8 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Input** 0–24 dB. **XO 1/2/3** (30–500 Hz, 200 Hz–5 kHz, 1,5–16 kHz).
- Por banda: **Threshold** −24…0 dBFS y **Release** 1–1000 ms.
- **Ceiling** −12…0 dBFS (pico de muestra), **Final Release** 1–1000 ms, **Link** 0–100 %. Bypass con fundido y latencia compensada. 8 presets.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Latencia 192 muestras @48 kHz (2 × 2 ms). Bajo todos los umbrales: magnitud plana 20 Hz–18 kHz (desviación < 0,0001 dB), ganancia = Input.
- Techo: ruido y seno de 60 Hz con +18 dB → pico −0,300000 / −1,000000 / −5,999999 dBFS con techos −0,3 / −1 / −6.
- Umbral grave −18 dBFS: 40 Hz de −6,00 a −17,36 dBFS (fundamental); 5 kHz sin cambio (−20,000).
- Release y distorsión (50 Hz +12 dB al techo −1): H3 −18,6 / −30,7 / −48,5 dBc con 5 / 50 / 500 ms.
- Link 100 %: el canal bajo recibe la misma reducción (−26,0 dBFS); link 0 %: intacto (−14,000).
- CPU 1,1 % de un núcleo @48 kHz.
- Solo pico de muestra: no es un limitador true peak (para eso, 045).

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
