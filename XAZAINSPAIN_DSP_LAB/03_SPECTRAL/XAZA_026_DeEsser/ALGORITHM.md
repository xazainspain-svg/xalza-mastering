# Algoritmo (XAZA De-Esser 1.0.0)
`DSP/DeEsserEngine.h`, doble precisión interna.

1. Detector sobre la entrada sin retrasar: Split = paso banda RBJ de pico 0 dB (Q = Width); Wide/Shelf = paso alto de 2.º orden en Frequency. Enlace estéreo por máximo.
2. Seguidores de pico (ataque 0,5 ms, liberación Release) sobre |banda| y sobre |x|.
3. Exceso: Absolute = dB(banda) − Umbral; Relative = dB(banda) − dB(completa) − Umbral. El seguidor es homogéneo de grado 1, así que el cociente no depende de la ganancia de entrada. Sin decisión por debajo de −70 dBFS en la señal completa.
4. Reducción r = clamp(exceso·(1 − 1/Ratio), 0, Range).
5. Lookahead (opcional): audio retrasado 2 ms; r sustituida por su máximo deslizante en la ventana, con bajada suavizada (polo de lookahead/5) y subida inmediata.
6. Aplicación: Split y = x + (g−1)·BP(x) (|H| entre g y 1, BP y 1−BP complementarios en potencia); Wide y = g·x; Shelf dos etapas de primer orden y₁ = x + (√g−1)·HP1(x) con esquina en Frequency/2. Con r = 0 la salida es exactamente x.
7. Listen = señal del detector; Delta = x − y. Output con rampa de 20 ms.
