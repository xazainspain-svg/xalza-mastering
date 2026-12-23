# XAZA Pitch Corrector 2.3.0 (catálogo 061)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XPn1

Corrección de afinación de voz en tiempo real (escala, tonalidad o notas MIDI). Diseño propio, inspiración solo funcional (catálogo 061): no se copia código, aspecto, marca, nombres de controles exclusivos ni presets de ningún producto. Motor propio sin JUCE, reescrito en la 2.0.

## Controles
- **Song**: Key, Scale (16 escalas + Custom), botón con la tonalidad detectada («Heard …: use it»), Voice (tipo de voz: rango y latencia), MIDI (Off / notas sostenidas / nota exacta).
- **Círculo cromático**: notas permitidas (clic para activar o quitar), nota objetivo, tono cantado y corregido.
- **Correction**: Retune 0–400 ms, Humanize (afina el centro de la nota y conserva el vibrato del cantante), Flex, Hard Tune y Classic (cambia de nota en el instante en que la voz cruza a la siguiente: más saltos y trinos).
- **Harmony**: dos coros automáticos hechos con la propia voz (Double, 3rd/4th/5th/Octave above, 3rd/4th/6th/Octave below), siempre en notas de la escala; Level y Pan. Requiere elegir la tonalidad (o Chromatic = intervalo fijo).
- **Vibrato / Voice / Setup**: vibrato natural y creado; Transpose ±24 st, Fine, Formant, Throat, Formant Lock; Tracking y A4.
- **Live**: casi sin retardo, para cantar oyéndose afinado; con Transpose, Formant, Throat, MIDI o escalas con huecos de más de 4 semitonos pasa a la latencia de la 2.2. **Output**: Mix alineado en tiempo, Output. Bypass con latencia compensada.
- 10 presets de estilo y 6 de armonía; no cambian la tonalidad ni la escala.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Errores de octava del detector en 5 voces: 0,1–11 % de los marcos en 1.1.0, ≤ 0,08 % en 2.0.
- Voz masculina real, Retune 0: a menos de 10 ct de la nota el 96 % (1.1.0: 92 %); banda 5–14 kHz −0,0 dB (1.1.0: −1,8 dB).
- Armonías: a ≤ 9,4 ct de la nota de la escala (desafinación lenta intencionada, como un coro); en la voz real, tercera de 3–4 st el 88 % del tiempo.
- Transposición ±12 st: ≤ 0,07 ct y ≤ 0,01 dB en señal sintética.
- Latencia @48 kHz: Alto/Tenor 25 ms, 0,5 ms en Live (retardo real medio en la voz de prueba 3,1 ms; en la 2.2, 8,5 ms). A cambio Live afina algo menos fino: 69 % de los marcos a < 10 ct, 78 % en la 2.2.

## Limitaciones
- Monofónico (una voz), sin edición gráfica de notas (062).
- Transposiciones grandes hacia abajo (−12 st) pierden 2,7 dB de armonicidad y en Live el nivel oscila (desviación 1,8 dB).
- La tonalidad detectada puede ser la relativa (mismas notas).
- Una sola voz real; las demás son la misma voz transformada. Prueba en DAW pendiente (NO VERIFICADO).

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
