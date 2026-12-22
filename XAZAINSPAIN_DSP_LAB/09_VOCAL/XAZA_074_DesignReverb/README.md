# XAZA Design Reverb 1.3.0 (catálogo 074)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XDv1

Reverb algorítmica en la que se diseña la curva de decaimiento (RT60 frente a frecuencia) y la red la cumple: cada una de las 8 líneas lleva un ecualizador de atenuación (estantería baja, 8 campanas de octava, estantería alta) ajustado por mínimos cuadrados a esa curva. Diseño propio; inspiración solo funcional (catálogo 074: reverb de diseño con control de decaimiento por frecuencia). No se copia código, curvas, aspecto, marca ni presets de ningún producto.

## Botón COPY THIS ROOM
Escucha la caída de una sala real y construye la misma reverb. Pulsa el botón, dale al play y espera 12 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Decay** 0,3–20 s; **Low ×** / **Low Freq**, **Mid ×** / **Mid Freq** (región de una octava), **High ×** / **High Freq**: multiplicadores 0,25–4 del decaimiento.
- **Predelay** 0–250 ms, **Space** (longitudes ×0,35–×1,4, la curva se mantiene), **Diffusion**, **Modulation** (hasta 0,6 ms).
- **Low Cut** / **High Cut** solo en la reverb, **Width**, **Mix** (0 % = entrada intacta), **Output**, **Freeze** (bucle sin pérdidas, entrada muda), bypass. 8 presets.
- Pantallas: curva de decaimiento y envolventes previstas a 125 Hz / 1 kHz / 8 kHz.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Ajuste: RT realizado por cada línea en los 10 centros de octava = objetivo con error ≤ 0,001 %; ganancia de bucle máxima −0,306 dB (siempre con pérdidas).
- RT60 medido por octava (125 Hz–8 kHz, bandas de 4.º orden, 4 curvas: plana 2 s, graves ×2,5 / agudos ×0,3, medios ×3, 6 s graves ×0,5 / agudos ×0,25): desviación máxima 5,9 % frente a la previsión de banda (la banda de medida promedia la curva; ver TEST_REPORT).
- Freeze: energía de la cola −0,12 dB en 9 s. RT hasta 80 s con ruido a fondo de escala 30 s: finito, pico 4,81.
- Predelay exacto a la muestra (predelay + difusores + línea más corta). Mix 0 exacto. Correlación L/R de la cola 0,027; curtosis ≤ 3,41; Width 0 mono exacto; bloques idénticos. Latencia 0. CPU ≈ 2,8 % @48 kHz.

## Limitaciones
- Cambiar la curva o Space recalcula los filtros de golpe (sin fundido): puede oírse al mover esos controles con cola sonando (no medido).
- Longitudes, Q, frecuencias de las estanterías y forma de las regiones = HIPÓTESIS de diseño propio. Probado con señales sintéticas (NO VERIFICADO en DAW ni a oído).

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
