# XAZA Detune Widener 1.3.0 (catálogo 069)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XDw1

Ensanchador estéreo por desafinado: la señal (enfocada con un paso alto) alimenta voces desplazadas en tono hacia arriba a la izquierda y hacia abajo a la derecha, con retardo corto propio. Estilos Fixed, Spread (dos voces por lado) y Drift (desafinado que se mueve despacio). Diseño propio; inspiración solo funcional (catálogo 069): no se copia código, ajustes, aspecto, marca, nombres de modo ni presets de ningún producto.

## Botón DOUBLE, MONO-SAFE
Dobla la voz con el retardo que mejor aguanta en mono. Pulsa el botón, dale al play y espera 6 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Style**, **Detune** 0–30 cents, **Delay** 0–30 ms (además de los 10 ms del centro de la ventana), **Focus** (paso alto de las voces 20–1000 Hz: graves secos y mono), **Width**, **Mix** (0 % = entrada sin tocar), **Output**, bypass. 8 presets.
- Gráficos: mapa de voces (tono, retardo, posición; rango de Drift) y respuesta del Focus.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Tono de las voces (1 kHz): 5/15/30 cents → L +5,00/+15,00/+30,00, R −4,99/−15,01/−30,00 cents.
- Retardo de las voces a 0 cents exacto a la muestra (10 + Delay ms), ganancia 1,0000.
- Nivel de las voces con ruido blanco: −0,90 dB de media (la lectura cúbica fraccional recorta la octava superior), oscilación en ventanas de 50 ms ≤ 0,76 dB.
- Focus = paso alto previsto ±0,01 dB. Correlación L/R de las voces con entrada mono −0,001; Width 0 mono exacto; Mix 0 exacto; bloques 480/37 idénticos. Latencia 0. CPU 0,8 % (Fixed) / 1,4 % (Spread) @48 kHz.

## Limitaciones
- Desplazador de dos tomas cruzadas: con tonos puros el fundido entre tomas puede modular la amplitud (no medido con tonos; con ruido la oscilación es ≤ 0,76 dB). NO VERIFICADO a oído.
- La suma mono de las voces L (+) y R (−) produce batido lento (propio del efecto). Focus mantiene los graves fuera.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
