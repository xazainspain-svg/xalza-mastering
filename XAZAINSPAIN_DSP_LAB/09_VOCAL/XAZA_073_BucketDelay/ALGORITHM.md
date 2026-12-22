# Algoritmo — XAZA Bucket Delay

- Por canal: escritura = LowCut → Butterworth 4.º orden (f_c) → curva (lineal hasta |x| = 2 con techo suave 4, o tanh ADAA con Drive) → línea de retardo; lectura = Hermite cúbica en D + modulación (− 0,5 muestras con ADAA) → Butterworth 4.º orden (f_c).
- f_c = min(0,2·N/T, 0,45·fs): una línea de N etapas retrasa T = N/(2·f_reloj); su Nyquist es N/(4T); el filtro está al 80 % de ese valor. Se recalcula cada 32 muestras desde el tiempo deslizado (un polo de 120 ms).
- Realimentación: Single/Dual por canal; Ping-Pong entrada mono a L, L → R → L.
- Modulación: D(t) = T + A·sin(2π f t), A = (2^(c/1200) − 1)/(2π f)·fs, así la desviación de tono pico es c cents. R usa coseno.
- Salida: M/S con Width, Mix lineal, Output y bypass con fundido.
