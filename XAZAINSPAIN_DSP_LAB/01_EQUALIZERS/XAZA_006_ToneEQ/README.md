# XAZA Tone EQ 1.4.0 (catálogo 006)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XTn1

EQ tonal de mastering de 4 bandas amplias (Low, Low Mid, High Mid, High) con tres estilos de curva por banda y ganancia automática que mantiene el nivel, para comparar tono y no volumen. Fase mínima, latencia 0. Diseño propio: no se copia código, aspecto, marca ni presets de ningún producto.

## Botón BALANCE THE FOUR ZONES
Acerca graves, medios y agudos al equilibrio de una mezcla terminada. Pulsa el botón, dale al play y espera 10 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- Por banda: **On**, **Gain** ±12 dB, **Freq** (Low 20–600 Hz, Low Mid 80 Hz–2,5 kHz, High Mid 600 Hz–10 kHz, High 2–30 kHz), **Width** 0,3–4 octavas (campanas), **Style**, **Route** (Stereo, Mid, Side); Low y High además **Shape** (Bell o Shelf).
- Estilos: **Clean** (ancho constante; estantería 12 dB/oct), **Broad** (los realces pequeños son más anchos: Q de 0,4× a 0 dB hasta 1× a 12 dB; estantería de 6 dB/oct), **Contour** (estantería de 12 dB/oct con Q 1, con una pequeña joroba opuesta pasado el codo).
- **Auto Gain** (activado por defecto) y **Output** ±12 dB. Bypass con fundido. 8 presets.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Todo a 0 dB (auto gain activado): salida = entrada bit a bit.
- Señal procesada frente a la curva diseñada: 0,00000 dB en los tres estilos.
- Broad: campana de 1 oct a +3 dB mide 1,75 oct entre puntos de media ganancia (Clean 1,00); a +12 dB, igual que Clean. Estantería Broad: +3,000 dB en f (1.er orden). Contour: −0,442 dB de joroba con +6 dB.
- Auto gain: ruido rosa (20 Hz–20 kHz) a la salida frente a la entrada entre −0,035 y +0,024 dB en 4 ajustes (compensaciones de +0,08 a −10,13 dB).
- Rutas Mid / Side exactas (±0,000 dB). Bloques de cualquier tamaño: salida idéntica. Un cambio brusco de +12 dB se desliza: paso máximo de la envolvente 0,315 dB por ms.
- CPU a 48 kHz: 0,10 % (estático), 1,25 % mientras se automatiza una ganancia. ASan/UBSan limpio. pluginval nivel 10: 4/4 SUCCESS.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
