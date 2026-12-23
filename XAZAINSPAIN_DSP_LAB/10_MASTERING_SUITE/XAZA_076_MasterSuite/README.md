# XAZA Master Suite 1.4.0 (catálogo 076)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XMu1

Cadena de mastering modular con arquitectura propia que integra, sin cambios, los motores del laboratorio: EQ (006 Tone EQ), Dynamics (011 Transparent Comp), Multiband (025, 3 bandas), Saturate (032 Twin Drive), Image (056 Multiband Imager) y Limit (045 True Peak Limiter), más el medidor de sonoridad de 058 a la salida. Inspiración solo funcional (suite de mastering integral).

## Botón MASTER IT
Hace un primer máster completo: tono, pegada, bajo firme y volumen. Pulsa el botón, dale al play y espera 12 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Uso
- **CHAIN**: seis ranuras eligen el orden (entrada → salida). Un módulo repetido cuenta una vez (primera ranura; las siguientes se marcan «duplicate: ignored»). Los módulos no colocados quedan apagados.
- **MODULE**: pestañas por módulo con su ON, su vista (curva de EQ, curva estática del compresor, reducción por banda, armónicos, anchura, reducción del limitador) y sus controles.
- **OUTPUT**: LUFS corto plazo / integrado / momentáneo, true peak, LRA (BS.1770, motor 058), latencia y Output.
- 9 presets (Init, Gentle Master, Streaming -1 dBTP, Loud Modern, Warm Analog Chain, Wide & Open, Tight Low End, Glue Only, Limiter Only).

## Diseño
- Latencia **constante**: suma de las latencias de los módulos (614 muestras @48 kHz: Saturate 63 + Limit 551), sea cual sea el orden o los ON.
- Cada módulo va en un envoltorio con su seco retardado y fundido de 20 ms; apagado = seco exacto. Cambiar el orden funde la salida a 0 en 5 ms, cambia y vuelve en 5 ms.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Todo apagado: salida = entrada retardada 614 muestras, diferencia 0.
- Cada módulo solo en la suite = su motor independiente retardado: diferencia 0 en los 6.
- Orden EQ→SAT y SAT→EQ = composición de los motores (diferencia 0); los dos órdenes difieren hasta 0,246.
- Todo activo con +12 dB al limitador (techo −1 dBTP): true peak de salida −1,459 dBTP.
- Bloques 512 vs 37: idénticos. pluginval nivel 10 OK (proceso aparte y en proceso). ASan/UBSan limpio.
- CPU: 15,9 % de un núcleo a 48 kHz (los seis módulos corren siempre; ver IMPROVEMENTS.md).

## Compilar
`cmake -S . -B build && cmake --build build --config Release` desde esta carpeta dentro del repositorio (usa las carpetas DSP de 006, 011, 025, 032, 045, 056 y 058).
