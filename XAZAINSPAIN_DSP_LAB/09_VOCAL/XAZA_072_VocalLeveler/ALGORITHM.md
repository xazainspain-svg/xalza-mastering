# Algoritmo — XAZA Vocal Leveler

1. Detector: potencia media de los canales (tras paso alto opcional de 2.º orden solo en el detector), un polo de 5 ms → nivel RMS en dB.
2. Puerta: g_gate = max(−40, 3·(nivel − umbral)) bajo el umbral; suavizada en dB: abre con 0,5 ms, cierra tras 50 ms de mantenimiento con 80 ms.
3. Compresor: umbral −0,36·C dBFS, ratio 1 + 0,05·C, rodilla cuadrática 12 dB; seguidor en dB con ataque 5 ms y release 60/150/400 ms.
4. Make-up automático = −G(−18 dBFS RMS). Ganancia total = puerta + compresor + make-up + Output (parámetros suavizados 20 ms).
5. Techo: r[n] = min(1, techo / max|x_c|) sobre la señal ya procesada; mínimo deslizante en L+1 muestras (cola monótona), release 60 ms, media móvil de L+1 muestras; la señal se retrasa L = round(2 ms·fs). Toda media que afecta a la muestra m contiene solo valores ≤ r[m], así que |y| ≤ techo (salvo redondeo a float).
