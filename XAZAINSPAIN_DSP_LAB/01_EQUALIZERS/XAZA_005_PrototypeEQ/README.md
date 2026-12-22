# XAZA Prototype EQ 1.3.0 (catálogo 005)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XPt1

EQ paramétrico de mastering de 8 bandas en el que los cortes se eligen por prototipo de filtro: Butterworth, Bessel, Chebyshev (0,5 dB) o Linkwitz-Riley, de 6 a 48 dB/oct. Cada banda puede ir a Stereo, Left, Right, Mid o Side. Fase mínima, latencia 0. Diseño propio: no se copia código, aspecto, marca ni presets de ningún producto.

## Botón FRAME THE SOUND
Encuentra dónde empieza y acaba el sonido y filtra lo que sobra a ambos lados. Pulsa el botón, dale al play y espera 8 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles por banda
- **On**, **Route** (Stereo, Left, Right, Mid, Side), **Type** (Bell, Low Shelf, High Shelf, Low Cut, High Cut, Band Pass, Notch, Tilt, All Pass).
- **Freq** 10 Hz … 30 kHz, **Gain** ±24 dB (campana, estanterías, tilt), **Q** 0,1 … 30.
- **Order**: cortes 6 … 48 dB/oct (Linkwitz-Riley redondea los órdenes impares hacia arriba); estanterías 6 dB/oct (sin Q) o 12 dB/oct (con Q).
- **Prototype** (cortes): Butterworth = banda pasante más plana; Bessel = retardo de grupo más plano y codo más suave (−3 dB en f); Chebyshev = codo más brusco con 0,5 dB de rizado (−0,5 dB en f); Linkwitz-Riley = −6 dB en f, el corte grave y el agudo a la misma f suman plano.
- **Output** ±24 dB. Bypass con fundido. 8 presets. La curva muestra las bandas Stereo y las de la ruta de la banda seleccionada.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Sin bandas activas: salida = entrada bit a bit.
- Órdenes 1 … 8: Butterworth y Bessel −3,005 … −3,015 dB en f; pendiente 6,02·n dB/oct (±0,16); Chebyshev entre −0,504 y 0 dB en la banda pasante, −0,500 … −0,505 dB en f; Linkwitz-Riley −6,021 dB en f y LP ± HP plano (0,0000 dB, 20 Hz … 16 kHz).
- Retardo de grupo (paso bajo 2 kHz, de 50 Hz a 1,5 kHz): Bessel varía 0,31 % (orden 4) y 0,01 % (orden 8); Butterworth 46,7 % y 41,5 %.
- 8 bandas de todos los tipos: señal procesada frente a la curva diseñada 0,00000 dB.
- Notch −240 dB en f (cero exacto); All Pass 0,00000 dB; estantería de 1.er orden +6 dB: +3,000 dB en f.
- Rutas Left / Right / Mid / Side: −12,000 dB donde deben y 0,000 dB (o silencio) donde no.
- Salida idéntica con bloques de 512, 1, 37 y 256 muestras. ASan/UBSan limpio. pluginval nivel 10: 4/4 SUCCESS.
- CPU a 48 kHz: 0,27 … 0,45 % de un núcleo (8 bandas, incluso con cortes de 48 dB/oct).

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
