# ALGORITMO — XAZA Spectrum Analyzer

1. **Captura (hilo de audio).** `Engine::process` copia L/R a un anillo SPSC de 2^17 muestras y guarda el pico de entrada. No modifica el buffer. Si la interfaz no lee, las muestras viejas se descartan (el lector salta al tramo más reciente).
2. **Frames (hilo de interfaz).** Historial circular de N muestras; cada N/4 muestras se forma la señal del canal elegido (M = (L+R)/2, S = (L−R)/2, L, R o, en Max L/R, se analizan L y R y se toma el máximo por bin), se aplica Hann periódica y FFT real.
3. **Escala.** Potencia por bin |X_k|²·(2/(N·cg))², con cg = ganancia coherente de Hann (0,5). Un seno de amplitud A centrado en un bin da A² → 20·log10(A) dBFS (nivel de pico del seno).
4. **Promedio.** p ← a·p + (1−a)·P con a = exp(−salto/(fs·T)); T = 0 sustituye. El pico es el máximo de la curva promediada; el largo plazo es la suma de P de todos los frames dividida por su número.
5. **Curva.** Para cada punto de la pantalla (log 20 Hz–20 kHz): con suavizado 1/n oct, media de potencia de los bins en [f·2^(−1/2n), f·2^(1/2n)]; sin suavizado, máximo de los bins entre puntos vecinos (o interpolación lineal si no hay bin). Se suma Slope·log2(f/1000).
6. **Lectura del cursor.** Máximo local ±k bins; offset d = (2α−1)/(α+1) con α = |X_vecino|/|X_k| (estimador de dos bins exacto para Hann); nivel = |X_k| / W(d), W(d) = sinc(d)/(1−d²).
