# XAZA Multiband Imager 1.4.0 (catálogo 056)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XMi1

Imagen estéreo en 4 bandas (cortes LR4): en cada banda, **Width** del lado existente (0–200 %) y **Widen**, un ensanchamiento compatible con mono (copia decorrelacionada del centro de esa banda añadida como lado). La magnitud de la suma mono no cambia nunca. Latencia 0.

## Botón SOLID LOWS, WIDE HIGHS
Graves firmes en el centro y agudos abiertos, banda por banda. Pulsa el botón, dale al play y espera 8 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Xover 1 / 2 / 3** (40–500 / 150–3000 / 1000–12000 Hz; en orden, ≥ 1/2 octava).
- Por banda (Low, Low Mid, High Mid, High): **Width** y **Widen** (0–100 %). **Size** de la red de pasa-todo, **Output**, Bypass con fundido. 9 presets.
- Vista: ancho y ensanchamiento por banda, correlación medida por banda y vectorscopio de la salida.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Neutro (Width 100 %, Widen 0): Mid y Side planos, 0,00000 dB.
- Suma mono con todo al máximo (Widen 100 % en las 4 bandas, Width 0/200/50/150 %): magnitud 0,00000 dB de 30 Hz a 12 kHz.
- Bandas independientes: Low al 0 % → lado −54,5 dB a 25 Hz; Low Mid sin tocar −0,07 dB a 400 Hz; High al 200 % → +6,01 dB a 16 kHz. Ensanchar solo High Mid: correlación de esa banda +0,001, las demás +1,000.
- Correlación por banda frente a Widen igual a la teoría (1 − a²)/(1 + a²) (p. ej. 0,60 a 50 %).
- CPU: 0,40 % de un núcleo a 48 kHz. pluginval nivel 10 OK.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
