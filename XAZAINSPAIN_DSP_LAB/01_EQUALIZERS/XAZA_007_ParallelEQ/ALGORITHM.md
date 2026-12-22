# ALGORITHM — XAZA Parallel EQ

- Red paralela: y = x + Σ s_k·a_k·F_k(x), con a_k = |10^(G_k/20) − 1| (s = +1 realce, −1 corte).
- F_k: campana → paso banda de 2.º orden con 0 dB y 0° en f (ganancia exacta G en f si la banda está sola); estantería grave → paso bajo de 2.º orden (Q); aguda → paso alto de 2.º orden (Q). Biquads bilineales con prewarp en f (fase y ganancia exactas en f, necesarias para que la suma sea la prevista).
- Un corte 1 − a·F con a < 1 deja los ceros en el semiplano izquierdo: la red es de fase mínima.
- Después: paso alto y paso bajo Butterworth de 2.º orden (Q 0,707). Estéreo enlazado.
- Ganancia, frecuencia, Q, filtros y salida se deslizan 20 ms; coeficientes cada 32 muestras. Banda a 0 dB: fuera del cálculo. Latencia 0.
