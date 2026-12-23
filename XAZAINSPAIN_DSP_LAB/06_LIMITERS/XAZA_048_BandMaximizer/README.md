# XAZA Band Maximizer 1.4.0 (catálogo 048)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XBm1

Maximizador de sonoridad que limita en seis bandas antes de un limitador final de pico de muestra. Así, un pico fuerte de graves no baja todo el espectro. Diseño propio, inspiración solo funcional (catálogo 048): no se copia código, aspecto, marca ni presets de ningún producto.

## Botón LOUD, NOT DULL
Sube el volumen y busca el ajuste que menos cambia el tono. Pulsa el botón, dale al play y espera 8 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Input** 0–24 dB, **Ceiling** −12…0 dBFS (pico de muestra).
- **Spectral** 0–100 %: cuánto de la limitación se hace por bandas (0 = solo limitador de banda ancha).
- **Release** 5–1000 ms (bandas y final), **Adaptive** 0–100 %: release de cada banda escalado según su frecuencia.
- **Link** 0–100 %, **Delta**. Bypass con fundido y latencia compensada. 8 presets.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Latencia 168 muestras @48 kHz (2 + 1,5 ms). Bajo el techo: salida = suma de bandas retardada (error 3,0e-8; la suma LR4 es un pasa-todo, no copia bit a bit).
- Techo: ruido + dos tonos con +18 dB → −0,300000 / −1,000000 / −5,999999 dBFS con Spectral 0, 50 y 100 %.
- Modulación de agudos por graves (50 Hz −6 dBFS + 5 kHz −20 dBFS, +12 dB al techo −1, release 40 ms): bandas laterales de 5 kHz −23,9 dB con Spectral 0 y −33,1 dB con 100 %.
- H3 de 50 Hz (+12 dB al techo −1, release 30 ms, Spectral 100 %): −27,4 dBc con Adaptive 0 y −35,2 dBc con 100 %.
- CPU 1,6 % de un núcleo @48 kHz.
- Solo pico de muestra: para true peak, 045.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
