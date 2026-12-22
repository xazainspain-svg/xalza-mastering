# Algoritmo (XAZA Spectral Ducker 1.0.0)
`DSP/SpectralDuckerEngine.h`, doble precisión interna, latencia constante N.

1. STFT raíz-Hann (WOLA), salto N/4, N = 1024 / 2048 / 4096 según la frecuencia de muestreo (~47 Hz por bin). El sidechain pasa por su propia STFT alineada con la principal (mismo anillo y misma trama).
2. Potencia del sidechain (media L/R) en 31 tercios de octava con solapamiento fraccional de bins, en dBFS (un seno de fondo de escala = 0 dB).
3. Envolvente por banda en dB con Attack (subida) y Release (bajada) a ritmo de trama.
4. Corte bruto r = clamp((envolvente − Threshold)·Amount, 0, Range) × peso de región (Low/High, 4.º orden).
5. Extensión a bandas vecinas con un núcleo triangular de máximo (±Resolution/2 octavas): el corte se ensancha sin perder profundidad y nunca pasa de Range.
6. Ganancia por bin = −corte interpolado en log-frecuencia entre centros de banda, real (fase cero), aplicada a la principal; síntesis por solapamiento-suma.
7. Seco = principal retrasada N. Salida = seco + mix·(procesado − seco), × Output. Delta = procesado − seco.
