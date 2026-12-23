# XAZA Zero Clip 1.4.0 (catálogo 044)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XZc1

Clipper con latencia 0 por defecto. Con Oversampling Off recorta muestra a muestra: latencia 0 y el pico nunca pasa del techo. Para menos alias ofrece 2x/4x/8x con filtros IIR de fase mínima (sin lookahead): 4–6 muestras de latencia @48 kHz, comunicada al host. Cuatro curvas, Mix, Delta y Gain Match. Diseño propio, inspiración solo funcional (catálogo 044): no se copia código, aspecto, marca ni presets de ningún producto.

## Botón RECORD HOT, NO OVERS
Prepara la grabación para ir alta sin pasarse, con latencia cero. Pulsa el botón, dale al play y espera 8 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Input** 0–24 dB, **Ceiling** −12…0 dBFS, **Curve** Hard / Cubic / Tanh / Algebraic.
- **Oversampling** Off / 2x / 4x / 8x. **Mix** 0–100 %, **Delta** (solo lo recortado), **Gain Match** (÷ Input), **Output** ±12 dB. Bypass con fundido. 8 presets.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Off: latencia 0; Hard bajo el techo idéntico bit a bit; pico con +18 dB sobre techo −6: −6,0000 dBFS (Algebraic −6,017).
- 2x / 4x / 8x: magnitud 20 Hz–20 kHz plana (< 0,0001 dB); retardo de grupo a 1 kHz 3,95 / 5,47 / 6,00 muestras, a 10 kHz 5,00 / 6,59 / 7,12 @48 kHz; latencia comunicada 4 / 5 / 6.
- Picos con oversampling (1 kHz +18 dB, techo −6, Hard): −3,2 / −3,3 / −3,3 dBFS (el filtro deja pasar picos).
- Alias peor bajo 20 kHz, 15 kHz −6 dBFS +12, Hard: Off −13,2 · 2x −36,1 · 4x −45,3 · 8x −56,4 dBc; Tanh 8x −133,7 dBc.
- CPU @48 kHz: Off 0,37 %, 2x 1,0 %, 4x 1,9 %, 8x 2,5 % de un núcleo.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
