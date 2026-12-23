# XAZA Mode Limiter 1.4.0 (catálogo 052)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XMo1

Limitador de mastering con cuatro modos (leyes de ganancia) y detección opcional de picos entre muestras (ISP). Diseño propio, inspiración solo funcional (catálogo 052): no se copia código, aspecto, marca ni presets de ningún producto.

## Botón CLUB LOUD
Volumen de club (−8 LUFS) con el modo que más respeta el bombo. Pulsa el botón, dale al play y espera 8 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Input** 0–24 dB, **Ceiling** −12…0 dBFS (pico de muestra exacto en todos los modos), **Release** 5–1000 ms, **Link**.
- **Mode**: Modern (lookahead 1,5 ms), Classic (5 ms), Aggressive (0,3 ms, mitad de release), Soft (1,5 ms con rodilla suave desde 6 dB bajo el techo).
- **ISP Detection**: detecta y limita también los picos entre muestras (interpolación ≥ 4x, método BS.1770). Baja el true peak; no es un techo true peak garantizado (para eso, 045).
- **Delta**. Bypass con fundido y latencia compensada. 8 presets.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Latencia 256 muestras @48 kHz (5 ms + 16 del detector, fija). Bajo el techo: copia retardada bit a bit.
- Techo: ruido y 60 Hz con +18 dB → −0,300000 dBFS en los 4 modos, con y sin ISP.
- ISP (seno fs/4 a 45°, techo −1): true peak 8x +2,10 dBTP sin ISP, −0,91 dBTP con ISP.
- H3 de 50 Hz (+12 dB al techo −1, release 100 ms): Classic −44,9, Modern −33,8, Aggressive −27,2 dBc.
- Soft: 1 kHz a −3 dBFS bajo techo 0 → −3,139 dBFS (ley: −3,139); Modern lo deja en −3,000.
- CPU 1,9 % de un núcleo @48 kHz (las 8 ganancias corren siempre).

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
