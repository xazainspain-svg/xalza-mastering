# XAZA Spectral Ducker 1.4.0 (catálogo 027)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XSd1

Ducking espectral por sidechain: baja la señal principal solo en las zonas de frecuencia donde el sidechain (p. ej. una voz) tiene energía, para que ambos se oigan sin bajar el nivel de todo. Latencia fija N (1024 a 44,1/48 kHz = 23,2/21,3 ms; 2048 a 88,2/96; 4096 a 176,4/192).

## Botón FIT THEM TOGETHER
Descubre dónde chocan dos pistas y abre hueco solo ahí (con sidechain). Con la guía en el sidechain: pulsa el botón, dale al play y espera 8 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Uso
Inserta el plugin en la pista o bus que debe dejar sitio y envía la otra pista a su entrada **Sidechain** (bus auxiliar del plugin en el DAW). Sin sidechain, la salida es la entrada retrasada, sin cambios.

## Controles
- **Amount** (0–100 %): dB de corte por cada dB que el sidechain supera el umbral, en cada banda.
- **Threshold** (−80 … 0 dBFS): nivel de banda del sidechain donde empieza el ducking. **Range** (0–24 dB): corte máximo.
- **Attack** (1–200 ms), **Release** (10–2000 ms), **Resolution** (0,33–3 oct): cuánto se extiende un corte a las bandas vecinas (sin perder profundidad).
- **Low / High** (bordes de 4.º orden), **Mix** alineado, **Delta** (lo que se quita), **Output**, Bypass con fundido de 20 ms. 9 presets.
- Vista por tercio de octava: nivel principal (barras), sidechain (verde) y corte (ámbar).

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Latencia exacta N; con sidechain silencioso o ausente, salida = entrada retrasada (error 0).
- Sidechain 1 kHz a −12 dBFS (Amount 50 %, Range 12): principal −10,30 dB en 1 kHz; 125 Hz +0,00, 500 Hz −0,09, 2 kHz −0,00, 8 kHz +0,00 dB.
- Bajo el umbral no hay corte (0,0000 dB); Amount escala el corte (25 % → 2,47 dB frente a 9,90 al 100 %); Range 4 → 3,999 dB.
- Release 150 ms: el corte desaparece 1 s después de parar el sidechain (0,0000 dB).
- CPU: 1,61 % de un núcleo a 48 kHz (8,2 % a 192 kHz). pluginval nivel 10 OK (con bus sidechain).

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
