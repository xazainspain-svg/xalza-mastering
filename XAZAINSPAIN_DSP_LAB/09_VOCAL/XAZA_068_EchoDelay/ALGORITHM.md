# Algoritmo — XAZA Echo Delay

- Dos líneas de retardo (máx. 4 s) con lectura Hermite cúbica. Single: una por canal con el mismo tiempo. Dual: tiempos L/R. Ping-Pong: entrada (L+R)/2 → línea L; L realimenta a R y R a L (periodo 2T).
- Escritura: w = forma( corte graves( corte agudos( banda de carácter( entrada + feedback·eco ) ) ) ). Las repeticiones k pasan k veces por los filtros: nivel(k, f) = k·pase(f) + (k−1)·20·log10(feedback).
- Carácter: Clean = identidad hasta ±2 con techo suave tanh en ±4; Tape = tanh; Analog = tanh(x+0,25) − tanh(0,25) (pares); Lo-Fi = x/√(1+x²). Drive: g = 10^(24·Drive/20), y = curva(g·x)/g. Antialiasing ADAA de 1.er orden (antiderivadas log cosh y √(1+x²)); su medio sample de retardo se compensa en la lectura y su promedio (|cos(ω/2)|) y la lectura Hermite a 0,5 entran en la previsión del gráfico.
- Ancho de banda fijo por carácter (paso bajo 2.º orden Q 0,6): Tape 12 kHz, Analog 8 kHz, Lo-Fi 4 kHz.
- Modulación: D(t) = wow·A_w·sin(2π·0,55t) + flutter·A_f·sin(2π·6,5t), A = desviación de tono / (2π f) (0,5 % y 0,15 %). Canal R desfasado. Cambios de tiempo con suavizado de un polo (80 ms): el tono se desliza como un cabezal.
- Ducking: seguidor de pico (5 ms / 250 ms); reducción = Ducking·24 dB·clamp((nivel dB + 40)/40, 0, 1).
- Width por M/S sobre los ecos; Mix lineal (0 = entrada exacta).
