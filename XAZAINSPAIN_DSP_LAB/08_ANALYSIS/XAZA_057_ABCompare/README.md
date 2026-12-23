# XAZA AB Compare 1.4.0 (catálogo 057)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XAb1

Comparador A/B con igualación de sonoridad. A = entrada principal (tu mezcla), B = entrada lateral "Reference" (pista de referencia enrutada al sidechain). Latencia 0. Escuchando A sin fundido en curso ni Mono, la mezcla sale bit a bit.

## Botón WHAT IS DIFFERENT?
Iguala el volumen de las dos mezclas y dice en qué se diferencian. Con la guía en el sidechain: pulsa el botón, dale al play y espera 12 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **A MIX / B REFERENCE**: conmutación con fundido (**Switch Fade** 5–200 ms).
- **Level Match** (ganancia solo sobre B): Off, Short-Term (últimos 3 s; se mantiene en pausas, finales y silencios) o Integrated (todo desde el último reset). **Reference Trim** ±24 dB añadido. **Mono** (L = R = (L+R)/2). **Reset Meters**. 6 presets.
- Medidores por lado (entradas sin igualar): momentáneo, corto plazo, integrado (BS.1770-4), true peak máximo y PLR; ganancia aplicada a B.
- Espectro superpuesto de A y de B ya igualada (1/6 oct) y curva de diferencia A − B.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Igualación con ruido rosa (B a +7 y −9 dB): la salida queda a −0,003 LU (corto plazo) y −0,000 LU (integrado) de A.
- Fundido de 20 ms con B = −A (peor caso): el salto máximo entre muestras no supera el de la señal estable más 2·A/longitud; tras el fundido la salida es B exacta.
- Silencio en B tras 6 s: la ganancia se mantiene (+0,44 dB de deriva, no salta a +24 dB). Cambio de nivel de −12 dB en B: Short-Term lo sigue en unos 3 s.
- Salida y medidores idénticos con bloques de 1, 37, 512 y 4096 muestras. CPU 0,59 % de un núcleo a 48 kHz. pluginval nivel 10 OK.

## Uso en el DAW
Inserta el plugin en el bus máster (al final de la cadena) y envía la pista de referencia al sidechain del plugin, con esa pista silenciada en la salida del máster (por ejemplo, salida directa al sidechain y no al máster).

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
