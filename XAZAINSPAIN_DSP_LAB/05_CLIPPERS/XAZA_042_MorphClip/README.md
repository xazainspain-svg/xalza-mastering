# XAZA Morph Clip 1.4.0 (catálogo 042)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XMh1

Clipper cuya curva pasa de forma continua de suave (tanh) a dura con un solo control (Morph), en Stereo o Mid/Side, con Gain Match, Delta y Mix. Sobremuestreo 8x (4x a 96 kHz, 2x a 192 kHz) con ADAA y antiderivada exacta. Diseño propio, inspiración solo funcional (catálogo 042): no se copia código, aspecto, marca ni presets de ningún producto.

## Botón FIND THE SWEET SPOT
Busca el punto entre suave y duro que da más volumen con la misma limpieza. Pulsa el botón, dale al play y espera 6 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Drive** 0–24 dB. **Morph** 0 % (tanh) – 100 % (corte duro). **Ceiling** −12…0 dBFS.
- **Mode** Stereo / Mid/Side (en M/S el techo se aplica a Mid y Side: los picos L/R pueden llegar al doble). **Gain Match**, **Delta**, **Mix** 0–100 %, **Output** ±12 dB. Bypass con fundido y latencia compensada. 8 presets.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Mix 0: salida = entrada retrasada 63 muestras @48 kHz, bit a bit, en Stereo y M/S. Antiderivada = curva (7,2·10⁻¹⁰).
- Señal baja: ganancia = Drive (o unidad con Gain Match) ≤ 0,0008 dB con cualquier Morph.
- 1 kHz −6 dBFS drive +12: H9 −53,5 / −39,3 / −32,9 dBc con Morph 0 / 50 / 100 %.
- M/S: entrada mono idéntica a Stereo; solo lado → L+R = 0 exacto. Delta = salida − Drive·entrada (5,6·10⁻⁸).
- Alias 15 kHz −6 dBFS drive +12: Morph 50 % −87,3; 0 % −138,7; 100 % −81,6 dBc.
- Bloques de cualquier tamaño: salida idéntica. CPU 5,0 % de un núcleo @48 kHz. ASan/UBSan limpio. pluginval nivel 10: 4/4 SUCCESS.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
