# XAZA Dense Reverb 1.4.0 (catálogo 067)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XDr1

Reverb algorítmica densa de cola larga: reflexiones tempranas calculadas con un modelo de fuentes imagen (sala rectangular) y cola de 16 líneas con decaimiento en tres bandas. Espacios Studio, Hall, Cathedral y Chamber. Diseño propio; inspiración solo funcional (catálogo 067): no se copia código, afinaciones, aspecto, marca, nombres de modo ni presets de ningún producto.

## Botón KEEP THE WORDS CLEAR
Da espacio a la voz sin tapar las sílabas. Pulsa el botón, dale al play y espera 10 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Space**, **Decay** (RT60 medio 0,2–20 s), **Predelay** 0–200 ms (solo cola; las tempranas mantienen su tiempo geométrico), **Size** 50–200 %, **Diffusion**.
- **Low Decay / Low Freq** y **High Decay / High Freq**: RT60 por debajo/encima de cada cruce como multiplicador de Decay.
- **Modulation** (aleatoria suave, interpolación pasa-todo), **Early**, **Late**, **Width**, **Mix** (0 % = entrada sin tocar), **Output**, bypass. 8 presets.
- Gráficos: RT60 previsto frente a frecuencia y reflexiones tempranas del modelo (L arriba / R abajo) con la envolvente tardía.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- RT60 a 1 kHz frente a Decay (4 espacios × 0,8/2,5/6 s): error máximo 3,5 %.
- Bandas (filtros de 4.º orden): low ×2 / high ×0,5 → 60 Hz 3,72 s (previsto 3,81), 12 kHz 1,20 s (1,20); low ×0,5 → 60 Hz 1,13 s (1,03). Criterio ±25 %.
- Primera reflexión Hall a 1,46 ms (modelo 1,48 ms); 22 fuentes imagen.
- Mix 0 idéntico a la entrada; Width 0 mono exacto; correlación L/R de cola −0,005; curtosis ≤ 3,39 desde 80 ms (densa).
- Estable con 20 s, graves ×3 y modulación máxima (pico 2,74 con ruido a fondo de escala). Latencia 0. CPU 1,7–2,5 % de un núcleo @48 kHz.

## Limitaciones
- Las tempranas usan entrada mono (L+R) y un modelo de orden 1–2 con sombra de cabeza simple (HIPÓTESIS de diseño).
- Probado con señales sintéticas (NO VERIFICADO en DAW ni a oído).

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
