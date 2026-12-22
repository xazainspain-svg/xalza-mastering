# XAZA Multiband Saturator 1.3.0 (catálogo 031)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XMs1

Saturación armónica por bandas para mezcla y máster: divide la señal en 2–4 bandas Linkwitz-Riley de 4.º orden (suma plana), satura cada banda con su propia curva, drive, armónicos pares y mezcla, con sobremuestreo y antialiasing ADAA.

## Botón EVEN HEAT
Calienta cada banda por igual, para que el bajo no se coma la saturación. Pulsa el botón, dale al play y espera 6 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
| Control | Rango | Función |
|---|---|---|
| Bands | 2 / 3 / 4 | Número de bandas |
| Crossovers | 20 Hz…20 kHz | Se arrastran en el gráfico (orden y separación mínima de 1/3 de octava forzados) |
| Oversampling | 2x / 4x / 8x | Latencia idéntica en los tres |
| Level Comp | on/off | Divide cada banda por su ganancia de pequeña señal: el DRIVE cambia el carácter, no el nivel de las partes suaves |
| Por banda: On / Solo | | Off = banda limpia (alineada); Solo = solo esa banda |
| Character | Soft, Warm, Smooth, Knee, Hard | tanh, cúbica, algebraica, rodilla cuadrática, recorte duro |
| Drive | 0…36 dB | Ganancia hacia la curva |
| Even | 0…100 % | Asimetría: añade armónicos pares |
| Mix / Trim | 0…100 % / −24…+12 dB | Mezcla con la banda limpia; nivel de la banda |
| Mix / Output / Delta | | Mezcla global, salida, escuchar solo lo que añade la saturación |

Interfaz: franja de frecuencias con cruces arrastrables y medidor de drive por banda (amarillo = por encima de 0 dBFS en la curva); curva de transferencia real de cada banda. 9 presets de fábrica.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Bandas apagadas: salida = árbol LR4 retrasado exactamente la latencia anunciada (error < 1e−5); magnitud plana ±0,0000 dB (20 Hz–20 kHz) con 2, 3 y 4 bandas.
- Latencia: 127 muestras @44,1/48 kHz, 63 @96 kHz, igual en 2x/4x/8x.
- Level Comp: ganancia de pequeña señal ±0,007 dB con drive 24 dB en las 5 curvas.
- Even 0 %: H2 −183,5 dBc (solo impares); Even 50 %: H2 −27,3 dBc.
- Aliasing (peor componente no armónica): tono 15 kHz −6 dBFS, Hard 18 dB: −23,9 / −65,1 / −72,5 dBc a 2x/4x/8x; Soft 18 dB: −27,1 / −66,9 / −110,3 dBc; tono 5 kHz Soft 12 dB: −98,9 / −147,6 / −146,6 dBc.
- Aislamiento: banda grave a 36 dB Hard deja un tono de 5 kHz con THD −175,8 dB.
- CPU @48 kHz (3 bandas, todas con drive): 5,5 % (2x), 8,0 % (4x), 18,8 % (8x) de un núcleo (medidas con variación de ±30 % en este contenedor).
- pluginval nivel 10 (con interfaz) OK.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
