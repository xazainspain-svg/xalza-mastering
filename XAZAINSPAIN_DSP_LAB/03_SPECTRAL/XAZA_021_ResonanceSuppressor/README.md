# XAZA Resonance Suppressor 1.4.0 (catálogo 021)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XRs1

Supresor dinámico de resonancias: en cada frecuencia compara el nivel con su entorno espectral y recorta solo lo que sobresale, mientras sobresale. Latencia fija de N muestras (1024 a 44,1/48 kHz = 21,3/23,2 ms; 2048 a 88,2/96; 4096 a 176,4/192).

## Botón FIND THE HARSH ZONE
Encuentra la zona áspera y calma solo lo que silba ahí. Pulsa el botón, dale al play y espera 8 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Depth** (0–24 dB): recorte máximo. **Amount** (0–100 %): qué parte del exceso se quita.
- **Selectivity** (0–24 dB): cuánto tiene que sobresalir un pico de su entorno para tocarlo. **Width** (0,25–3 oct): anchura del entorno con que se compara.
- **Attack** (1–100 ms) y **Release** (10–1000 ms) del recorte.
- **Low / High** (bordes de 4.º orden) y **Tilt** (±6 dB/oct alrededor de 1 kHz): dónde actúa.
- **Detection**: Stereo (enlazado L/R), Mid/Side (Mid y Side por separado), Mid only, Side only.
- **Mix** paralelo alineado, **Delta** (oír lo que se quita), **Output**, Bypass con fundido de 20 ms y latencia compensada. 9 presets.
- Vista: espectro de entrada, recorte actual por frecuencia y línea verde con el recorte máximo permitido (Depth × región).

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Latencia exacta N (impulso a 1024/1024/2048 muestras a 44,1/48/96 kHz). Sin nada que recortar, salida = entrada retrasada (error 0).
- Ruido rosado-ish + tono a 2,5 kHz (−20 dBFS), Depth 12: tono −11,97 dB; ruido 400–1200 Hz +0,001 dB, 5–10 kHz −0,031 dB.
- Ruido sin resonancias con ajustes por defecto: nivel −0,02 a −0,03 dB.
- Fuera de la región (pico 2 octavas por debajo de Low): −0,053 dB.
- Resonancia solo en Side: Mid only la deja (+0,000 dB), Side only la recorta (−11,97 dB) sin tocar el Mid (+0,0000 dB).
- CPU (un núcleo): 1,32 % estéreo / 2,09 % M/S a 48 kHz; 11,0 / 13,0 % a 192 kHz. pluginval nivel 10 OK.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
