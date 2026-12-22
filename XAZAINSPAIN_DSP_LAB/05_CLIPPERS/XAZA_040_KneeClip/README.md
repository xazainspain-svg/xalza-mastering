# XAZA Knee Clip 1.3.0 (catálogo 040)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XKc1

Clipper de carácter con codo ajustable: de corte duro a curva redonda que empieza a la mitad del techo, asimetría (pares) y "Colour" (estantería a 3 kHz antes del clipper, deshecha después: decide si recortan antes los agudos o los graves). Por debajo del codo es lineal. Sobremuestreo 8x (4x a 96 kHz, 2x a 192 kHz) con ADAA. Diseño propio, inspiración solo funcional (catálogo 040): no se copia código, aspecto, marca ni presets de ningún producto. Para techo True Peak garantizado usar 039 Precision Clip.

## Botón CLIP ONLY THE HITS
Recorta solo las puntas de los golpes. Pulsa el botón, dale al play y espera 6 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Input** 0–24 dB. **Ceiling** −12…0 dBFS. **Knee** 0–100 %. **Asym** 0–100 % (techo negativo hasta la mitad). **Colour** ±6 dB.
- **Guard** Off/On: On fija el pico de muestra exacto al techo tras la decimación, a costa de alias en agudos fuertes (por eso Off por defecto).
- **Mix** 0–100 % sobre la entrada alineada. **Output** ±12 dB. Bypass con fundido y latencia compensada. 8 presets.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Mix 0: salida = entrada retrasada 63 muestras @48 kHz, bit a bit. Antiderivada = curva (2,8·10⁻¹⁰).
- Bajo el codo: ganancia = Input, plana con cualquier Colour (≤ 0,0023 dB).
- Techo: Guard On → pico −6,0000 dBFS exacto; Guard Off → −4,59 dBFS (sobreimpulso del filtro de decimación, 1 kHz 0 dBFS +18 dB contra techo −6).
- 1 kHz −1 dBFS con techo 0: knee 0 % H3 −146,9 dBc (limpio), knee 100 % −30,2 dBc.
- Asym 100 %: H2 −18,4 dBc (simétrico −217,9). Colour +6: 6 kHz −3 dBFS H3 −19,0 dBc (Colour 0: −144,8).
- Alias 15 kHz −6 dBFS, Guard Off: knee 50 % +12 −97,2 dBc; knee 0 % +12 −81,6; +24 −84 dBc. Guard On: −21 a −23 dBc (K-024).
- Bloques de cualquier tamaño: salida idéntica. CPU 4,2 % de un núcleo @48 kHz. ASan/UBSan limpio. pluginval nivel 10: 4/4 SUCCESS.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
