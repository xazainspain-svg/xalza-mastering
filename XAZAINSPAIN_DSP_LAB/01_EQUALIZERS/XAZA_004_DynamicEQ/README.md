# XAZA Dynamic EQ 1.3.0 (catálogo 004)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XDq1

EQ de mastering de 6 bandas en el que cada campana o estantería puede ser dinámica: su ganancia se mueve con el nivel de su propia región de frecuencias (recorta cuando esa zona suena fuerte, o la realza). Fase mínima, latencia 0, ruta Stereo / Mid / Side por banda. Diseño propio: no se copia código, aspecto, marca ni presets de ningún producto.

## Botón TAME THE LOUD NOTES
Localiza las zonas que saltan en las notas fuertes y las sujeta solo en ese momento. Pulsa el botón, dale al play y espera 10 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles por banda
- **On**, **Type** (Bell, Low Shelf, High Shelf, Low Cut, High Cut), **Route** (Stereo, Mid, Side), **Freq** 10 Hz … 30 kHz, **Gain** ±24 dB (estática), **Q** 0,1 … 30, **Slope** de cortes 12/24/36/48 dB/oct.
- **Dynamic** (campanas y estanterías): **Threshold** −60 … 0 dB (RMS de la región de la banda), **Ratio** 1 … 20:1, **Range** −24 … +24 dB (negativo recorta, positivo realza), **Attack** 0,1 … 300 ms, **Release** 5 … 3000 ms. Rodilla fija de 6 dB.
- **Output** ±24 dB. Bypass con fundido. 8 presets.
- Curva: línea tenue = curva estática, línea brillante = curva con las ganancias dinámicas de ese momento. Barras de ganancia dinámica por banda en el panel derecho.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Sin bandas, o banda dinámica por debajo del umbral: salida = entrada bit a bit.
- 5 bandas estáticas: curva procesada frente al diseño 0,00000 dB (20 Hz … 16 kHz).
- Ganancia dinámica estable en el centro de la campana frente a la fórmula: −5,278 / −5,242 dB, −12,000 / −12,000 dB (tope de rango), −1,019 / −0,995 dB (rodilla), +5,519 / +5,495 dB y +6,000 / +6,000 dB (realce). Diferencia máxima 0,036 dB (rizado del detector de 5 ms).
- Selectiva: 100 Hz a −6 dBFS no mueve una campana dinámica de 1 kHz (0,000 dB).
- Tiempos (ataque 10 ms, release 200 ms): 63 % del rango a los 10,67 ms; 37 % a los 217,3 ms (incluye la caída del detector).
- Banda Side: con señal solo mid no cambia (−0,000 dB); con señal solo side, −12,000 dB = fórmula.
- Salida idéntica con bloques de 512, 1, 37 y 256 muestras.
- CPU a 48 kHz: 0,24 % (estático), 0,92–0,95 % de un núcleo con 3–5 bandas dinámicas. ASan/UBSan limpio. pluginval nivel 10: 8 de 9 pasadas OK (una caída sin reproducir, K-019).

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
