# Algoritmo (XAZA Tonal Balance 1.0.0)
`DSP/TonalBalanceEngine.h`, doble precisión interna, latencia constante N.

1. STFT con ventana raíz de Hann (WOLA), salto N/4; N = 2048 / 4096 / 8192 según la frecuencia de muestreo (bins de ~21–23 Hz).
2. Potencia enlazada por bin (media de |L|² y |R|²) agrupada en 31 tercios de octava (20 Hz–20 kHz) con solapamiento fraccional de bins: el ruido blanco da exactamente +3,01 dB/oct.
3. Promedio en potencia con constante Speed. Se congela si el nivel de la región (suma de bandas ponderada) está bajo Gate, o con Hold.
4. Desviación = nivel de banda − Tilt·log2(f/1 kHz). Se resta su media ponderada por la región (solo forma, no nivel) y se suaviza con un triángulo de ±Resolution/2 octavas.
5. Corrección = clamp(−Amount·desviación, −Max Cut, +Max Boost) × peso de región (paso alto/bajo de 4.º orden en Low/High), con transición de 100 ms por banda.
6. Ganancia por bin = corrección interpolada en log-frecuencia entre centros de banda, real (fase cero). Síntesis por solapamiento-suma.
7. Seco = entrada retrasada N muestras. Salida = seco + mix·(procesado − seco), × Output. Delta = procesado − seco.
