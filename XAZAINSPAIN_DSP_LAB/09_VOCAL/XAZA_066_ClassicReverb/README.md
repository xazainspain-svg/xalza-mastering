# XAZA Classic Reverb 1.4.0 (catálogo 066)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XCr1

Reverb algorítmica multimodo de carácter clásico: Room, Chamber, Hall, Plate y Ambience, con tres colores de ancho de banda (Clean, Warm, Dark). Diseño propio; inspiración solo funcional (catálogo 066): no se copia código, afinaciones, aspecto, marca ni presets de ningún producto.

## Botón ROOM IN TIME
Pone la reverb a tempo: la cola termina justo con el compás. Pulsa el botón, dale al play y espera 10 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Mode**, **Colour**. **Decay** (RT60 0,2–20 s), **Predelay** 0–250 ms, **Size** 50–150 %, **Early/Late**.
- **Bass Mult** (RT60 en graves respecto a Decay), **High Cut** (amortiguación dentro de la reverb; 20 kHz = apagado), **Low Cut** (paso alto de la señal húmeda).
- **Mod Rate**, **Mod Depth** (modulación de los retardos), **Width**, **Mix** (0 % = entrada sin tocar), **Output**, bypass. 8 presets (Vocal Plate, Drum Room, Large Hall, Warm Chamber, Dark Ambience, Long Pad, Snare Plate…).
- Gráficos: RT60 previsto frente a frecuencia (calculado con los mismos filtros del bucle) y patrón de reflexiones tempranas.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- RT60 a 1 kHz frente al control Decay (5 modos × 0,8/2,5/6 s, High Cut apagado): error máximo 1,7 %.
- Bass Mult 0,5/1/2: RT60 a 80 Hz 1,20/2,07/3,81 s para objetivos 1/2/4 s (la estantería de 1.er orden deja pasar parte del decaimiento medio); 4 kHz dentro de ±6 %.
- Mix 0: salida idéntica a la entrada. Cola L/R con correlación 0,006; curtosis de la cola ≤ 3,42 (gaussiana = 3: ecos densos). Width 0 = mono exacto.
- Estable con 20 s de decaimiento, graves ×2 y modulación máxima (pico 2,17 con ruido a fondo de escala). Latencia 0. CPU ≈ 1,3 % de un núcleo @48 kHz (estéreo).

## Limitaciones
- High Cut por debajo de 20 kHz también acorta algo el decaimiento en medios (filtro de 1.er orden en el bucle; el gráfico lo muestra).
- Probado con señales sintéticas (NO VERIFICADO en DAW ni a oído).

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
