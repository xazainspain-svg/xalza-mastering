# XAZA Vocal Matcher 1.4.0 (catálogo 064)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XVm1

Copia de una voz guía (sidechain) a un doblaje (pista donde va el plugin) tres cosas: el **timing**, la **afinación** y el **contorno de nivel**. Sirve para dobles, coros y ADR. Diseño propio, inspiración solo funcional (catálogo 064): no se copia código, aspecto, marca ni presets de ningún producto. Comparte el motor de timing con 063.

## Botón SET UP THE DOUBLE
Compara tiempo, afinación y nivel del doblaje con la voz principal y decide cuánto copiar. Con la guía en el sidechain: pulsa el botón, dale al play y espera 12 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Uso
1. Insertar en la pista del doblaje y enviar la guía al sidechain (**Guide**).
2. **CAPTURE** activado y reproducir la sección (se oye el doblaje sin cambios).
3. **CAPTURE** desactivado: se calculan los mapas (timing azul, afinación violeta, nivel naranja) y el doblaje suena igualado al reproducir.

## Controles
- **Timing**, **Pitch**, **Level** 0–100 %: cuánto de cada cosa se copia (Level por defecto 0 %; el doblaje conserva su nivel medio).
- **Pitch Detail** 0–100 %: 0 = solo la diferencia por nota; 100 = toda la curva de la guía (vibrato, deslizamientos).
- **Smoothing**, **Max Shift** (125/250/500 ms, fija la latencia), **Output**, bypass. 8 presets (Timing Only, Tight Double, Full Transfer, Harmony Stack…).

## Resultados (MEDIDO, Linux x64, voz sintética; detalle en TEST_REPORT.md)
- Timing: error de ataque 76 ms → 5,6 ms de media (máx. 14 ms).
- Afinación (doblaje 50 cents alto): 48,5 → 3,5 cents de media (máx. 10).
- Nivel por sílaba (±6 dB): desviación máx. 6,35 → 0,14 dB.
- Sin cambios / todo a 0 % / transporte parado: salida = entrada retardada exacta (−300 dB). Independiente del bloque.
- CPU ≈ 2,5 % de un núcleo @48 kHz con tiempo, afinación y nivel activos.

## Limitaciones
- Monofónico; cambio de afinación limitado a ±6 st por marco (saltos de octava del detector se pliegan). Al subir/bajar la afinación los formantes se mueven con ella (cambios típicos < 1 st).
- Sin ARA; la toma debe estar en los primeros 20 min de la línea de tiempo. Probado con voz sintética (NO VERIFICADO con voces reales).

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
