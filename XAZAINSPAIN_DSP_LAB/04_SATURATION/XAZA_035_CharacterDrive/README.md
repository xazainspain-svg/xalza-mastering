# XAZA Character Drive 1.4.0 (catálogo 035)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XCd1

Saturador de carácter con cuatro estilos de curva (Soft, Hard, Asym, Diode), drive de 0 a 36 dB y filtros después de la saturación (Low Cut, High Cut, Tone). Todas las curvas tienen ganancia 1 en pequeña señal: el drive decide cuánto se satura; con mucho drive el material fuerte sale más bajo (usar Output). Sobremuestreo 8x (4x a 96 kHz, 2x a 192 kHz) con ADAA. Diseño propio: no se copia código, circuito, aspecto, marca ni presets de ningún producto.

## Botón DIRT WITHOUT FIZZ
Busca suciedad de verdad y quita el siseo que deja la distorsión. Pulsa el botón, dale al play y espera 6 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Drive** 0–36 dB. **Style** Soft (tanh, solo impares), Hard (cúbica con codo duro, solo impares), Asym (tanh desplazada, pares + impares), Diode (límites desiguales, pares + impares).
- **Low Cut** 20 (off)–500 Hz, **High Cut** 2–20 kHz (20 = off), **Tone** ±6 dB (estantería 2 kHz), todos después de la curva.
- **Mix** 0–100 % sobre la entrada alineada. **Output** ±12 dB. Bypass con fundido y latencia compensada. 8 presets.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Mix 0: salida = entrada retrasada 63 muestras (@48 kHz), bit a bit. Antiderivadas = curvas (error 9·10⁻¹¹).
- Respuesta a −70 dBFS con drive +24 = filtros previstos, ≤ 0,0042 dB en los cuatro estilos.
- Drive +12, 1 kHz −12 dBFS: Soft/Hard H2 −217 dBc (solo impares); Asym H2 −17,3, Diode H2 −26,4 dBc.
- THD a −18 dBFS crece con el drive en los cuatro estilos (p. ej. Soft −57,6 → −8,5 dB de 0 a 36 dB).
- Alias 15 kHz a −6 dBFS con drive +12: −120 a −139 dBc según estilo; +24: −74 a −97; +36: −62 a −68 dBc (extremo, se informa).
- Bloques de cualquier tamaño: salida idéntica. CPU 8,2 % de un núcleo @48 kHz. ASan/UBSan limpio. pluginval nivel 10: 4/4 SUCCESS.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
