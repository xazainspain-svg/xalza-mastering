# XAZA Plate Reverb 1.3.0 (catálogo 070)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XPl1

Reverb de placa: sin reflexiones tempranas discretas, arranque inmediato y cola brillante y densa, con un "amortiguador" que fija el tiempo de decaimiento por bandas. Placas Large y Small. Diseño propio; inspiración solo funcional (catálogo 070): no se copia código, afinaciones, aspecto, marca ni presets de ningún producto o unidad.

## Botón GONE BY THE NEXT HIT
Hace que la cola desaparezca antes del siguiente golpe. Pulsa el botón, dale al play y espera 8 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Plate** (Large/Small), **Decay** (RT60 medio 0,3–8 s), **Predelay** 0–250 ms, **Density** (difusión de entrada), **Low Cut** (paso alto de entrada).
- **Bass Decay** (RT60 bajo ~250 Hz ×0,3–1,5), **Damping** (RT60 sobre Damp Freq ×0,1–1), **Damp Freq** 1–12 kHz.
- **Modulation**, **Width**, **Mix** (0 % = entrada sin tocar), **Output**, bypass. 8 presets.
- Gráficos: RT60 previsto frente a frecuencia y envolventes de decaimiento previstas a 125 Hz, 1 kHz y 8 kHz.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- RT60 a 1 kHz frente a Decay (Large/Small × 0,6/2/5 s): entre +3,4 % y +7,9 % (sesgo sistemático hacia más largo; criterio ±10 %).
- Bandas (filtros de 4.º orden): 60 Hz 2,95 s (previsto 2,94) con Bass ×1,5; 12 kHz 1,04 s (0,95) con Damping ×0,3. Alrededor de 250 Hz la medida sale hasta un 25 % más larga que la previsión (render.csv).
- Arranque: primera muestra 2,96 ms después del predelay; envolvente a −6 dB de su máximo a los 20 ms del predelay. Curtosis de la cola ≤ 3,97 desde 50 ms (densa).
- Mix 0 exacto; Width 0 mono exacto; correlación L/R −0,002; estable con controles al máximo (pico 4,19 con ruido a fondo de escala); bloques idénticos. Latencia 0. CPU 0,4–0,6 % @48 kHz.

## Limitaciones
- Las longitudes del tanque y las tomas son HIPÓTESIS de diseño propio. No modela la física de una placa (dispersión de ondas de flexión).
- Probado con señales sintéticas (NO VERIFICADO en DAW ni a oído).

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
