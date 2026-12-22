# XAZA Pitch Corrector 1.0.0 (catálogo 061)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XPn1

Corrección de afinación de voz en tiempo real (escala, tonalidad o notas MIDI). Diseño propio, inspiración solo funcional (catálogo 061): no se copia código, aspecto, marca, nombres de controles exclusivos ni presets de ningún producto. Motor portado del XAZA TUNE de la colección de mastering XAZA (código propio), sin JUCE.

## Controles
- **Tuning**: Input Type (Soprano, Alto/Tenor, Low Male, Instrument, Bass Instrument: rango de detección y latencia), Key, Scale (16 escalas + Custom, editable con el teclado de 12 notas), MIDI Target (Off / notas sostenidas / nota exacta), A4 415–466 Hz.
- **Correction**: Retune 0–400 ms, Humanize, Flex (deja las inflexiones expresivas lejos de la nota), Tracking (exigencia del detector), Hard Tune.
- **Vibrato**: Natural Vibrato 0–300 % (escala el del cantante), vibrato creado (forma, Rate, Depth, Delay, Onset).
- **Pitch / Formant**: Transpose ±24 st, Fine ±100 ct, Formant ±12 st, Throat 50–180 %, Formant Lock.
- **Output**: Mix (alineado en tiempo: mezcla seca/corregida sin filtrado de peine), Output. Bypass con fundido y latencia compensada. 8 presets.
- Pantalla: tono de entrada, salida y nota objetivo de los últimos 4 s; nota y desviación actuales.

## Resultados (MEDIDO, Linux x64, voz sintética; detalle en TEST_REPORT.md)
- Detector 82–880 Hz: error máximo 0,009 ct (voz), 0,013 ct (seno).
- Corrección (Do mayor, retune 0) desde +35/−40/+18 ct: salida a +0,08 ct de La4, nivel ±0,09 dB.
- Transposición ±5/7/12 st: error ≤ 0,08 ct; nivel −1,1 a −1,9 dB.
- Formantes: Lock / sin Lock / +4 st / Throat 125 %: envolvente a 1,000–1,010 de la ideal.
- Latencia Alto/Tenor 1200 muestras @48 kHz (25 ms = 2 periodos de 80 Hz). Ruido sin tono: idéntico retardado (−149 dB). Voz afinada: seco/húmedo −76,6 dB.
- Hard Tune en glissando 425–455 Hz: La4 ± 0,27 ct. MIDI exacto: 329,63 Hz. Vibrato creado 50 ct: −49,4…+49,3 ct.
- CPU 3,2 % de un núcleo @48 kHz.

## Limitaciones
- Monofónico (una voz). Sin modo gráfico de edición (el motor lo tiene; previsto para 062).
- Probado con voz sintética, no con voces reales (NO VERIFICADO).

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
