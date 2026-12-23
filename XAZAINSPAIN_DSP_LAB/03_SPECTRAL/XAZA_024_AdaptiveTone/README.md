# XAZA Adaptive Tone 1.4.0 (catálogo 024)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XAt1

Modelado tonal amplio (cuerpo, presencia, aire) cuya profundidad sigue el nivel del programa: con **Adapt** al 100 % no toca nada cuando la música está en el nivel de referencia o por encima, y da más cuerpo y aire cuanto más baja está (idea de compensación de sonoridad; la escala de 20 dB es HIPÓTESIS). Con Adapt 0 % es un EQ fijo. Latencia 0, fase mínima.

## Botón FULL AT LOW VOLUME
Compensa graves y aire en las partes suaves para que suenen llenas a bajo volumen. Pulsa el botón, dale al play y espera 12 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Body** (−6…+9 dB, estantería baja 40–400 Hz), **Presence** (−6…+6 dB, campana 0,8–6 kHz), **Air** (−6…+9 dB, estantería alta 3–16 kHz).
- **Amount** (0–100 %), **Adapt** (0–100 %), **Reference** (−40…0 dBFS RMS), **Speed** (50–3000 ms del detector).
- **Level Comp**: mantiene igual el nivel de ruido rosa (media de potencia de la curva 20 Hz–20 kHz). **Mix**, **Delta**, **Output**, Bypass con fundido de 20 ms. 9 presets.
- Vista: curva aplicada ahora (verde) y curva a profundidad completa (discontinua); medidor de nivel frente a la referencia con la profundidad resultante.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Amount 0 o ganancias 0: salida = entrada bit a bit. Bloques 1 / 37 / 512 / 4096: salida idéntica.
- Curva aplicada = curva mostrada: diferencia < 0,01 dB en 8 frecuencias de 40 Hz a 16 kHz.
- Adapt 100 %, referencia −18 dBFS, Body/Air +6: 0,000 dB a −10 y −18 dBFS; 3,000 a −28; 6,000 a −38; 9,0 a −48 y −60 dBFS (tope 1,5×).
- Level Comp con Body y Air +6 dB: ruido rosa +2,92 dB sin compensación → −0,00 dB con ella (ruido blanco +4,13 → +1,20 dB).
- CPU: 1,94 % de un núcleo a 48 kHz. pluginval nivel 10 OK.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
