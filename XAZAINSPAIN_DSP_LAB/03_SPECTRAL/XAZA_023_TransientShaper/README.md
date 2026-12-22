# XAZA Transient Shaper 1.3.0 (catálogo 023)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XTs1

Modelador de transitorios independiente del nivel, latencia 0: sube o suaviza el ataque y sube o reduce la cola de cada golpe o nota, sin umbral.

## Botón TIGHTEN THE HITS
Mide la separación entre golpes y los hace más secos y definidos. Pulsa el botón, dale al play y espera 6 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Attack** (−100 … +100 %) y **Sustain** (−100 … +100 %).
- **Attack Time** (1–50 ms): cuánto dura lo que se considera ataque. **Sustain Time** (30–2000 ms): cuánto dura la cola que se modifica.
- **Range** (3–24 dB): máximo realce o recorte.
- **Focus HPF** (Off, 20–500 Hz): paso alto solo en el detector (p. ej. que el bombo no dispare el proceso en un bus de caja).
- **Link** estéreo, **Mix** paralelo (alineado, latencia 0), **Delta**, **Output**, Bypass con fundido de 20 ms. 9 presets.
- Vista de 2 s con el nivel detectado y la ganancia aplicada.

Ojo: con Attack positivo los picos suben hasta Range dB. Deja margen (Output) o pon un limitador detrás.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Attack y Sustain a 0: salida idéntica a la entrada (bit a bit).
- Golpe con decaimiento de 80 ms, Range 12 dB: Attack +100 % → primeros 5 ms +11,33 dB y cola sin cambio (+0,00 dB); −100 % → −11,35 dB. Sustain +100 % → 100–300 ms +10,42 dB; −100 % → −9,87 dB.
- Independiente del nivel: la ganancia aplicada a −36 y −6 dBFS difiere como máximo 0,0008 dB.
- Tono estable con Attack y Sustain a +100 %: +0,000 dB (no toca lo estable).
- Un Sustain realzado nunca cae sobre el inicio del golpe siguiente (pico del inicio +0,0000 dB).
- CPU: 0,54 % de un núcleo a 48 kHz. pluginval nivel 10 OK.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
