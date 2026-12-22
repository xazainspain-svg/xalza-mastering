# Algoritmo (XAZA Resonance Suppressor 1.0.0)
`DSP/ResonanceSuppressorEngine.h`, doble precisión interna, latencia constante N.

1. STFT con ventana raíz de Hann (análisis y síntesis, WOLA), salto N/4; N = 1024 / 2048 / 4096 según la frecuencia de muestreo (resolución ~47 Hz en todas).
2. Potencia por bin según la detección: Stereo = máx(|L|², |R|²); Mid = |(L+R)/2|²; Side = |(L−R)/2|². Suavizado entre tramas (polo 0,8) y paso a dB.
3. Entorno espectral de cada bin k: media en dB de los bins entre k/√2^Width y k·√2^Width (mínimo ±2 bins), con sumas prefijas (O(1) por bin).
4. Exceso = nivel − entorno − Selectivity. Si > 0: objetivo = mín(Depth, exceso·Amount·peso de región). Peso de región = paso alto y paso bajo de 4.º orden en Low/High × tilt.
5. Estado por bin con ataque/liberación exponenciales a ritmo de trama; dilatación de un bin (máximo con los vecinos) para cubrir la fuga de la ventana.
6. Ganancia aplicada al espectro: Stereo = misma ganancia a L y R; Mid/Side = ganancias separadas a M y S y vuelta a L/R. Síntesis por solapamiento-suma.
7. Seco = entrada retrasada N muestras (el mismo anillo de entrada). Salida = seco + mix·(procesado − seco), × Output. Delta = procesado − seco. Mix y Output con rampas de 20 ms.
