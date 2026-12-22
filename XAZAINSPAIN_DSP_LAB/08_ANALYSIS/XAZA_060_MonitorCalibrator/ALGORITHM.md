# Algoritmo — XAZA Monitor Calibrator

1. Medición (Hz, dB) ordenada; interpolación lineal en log f sobre una rejilla de 1/48 oct de 10 Hz a fs/2 (extremos mantenidos).
2. Suavizado de fracción de octava: media en ±(fracción/2) octavas sobre la rejilla.
3. Normalización a la media 200 Hz–2 kHz.
4. Objetivo = Tilt · log2(f / 1 kHz).
5. Corrección = clamp(objetivo − medida, −MaxCut, +MaxBoost) · Amount, con fundido coseno a 0 dB en 1/3 oct fuera de Low/High.
6. Safe Gain: si el máximo es > 0 dB, se resta a toda la curva.
7. FIR de N coeficientes (4096 hasta 50 kHz, 8192 hasta 100 kHz, 16384 por encima):
   - Fase mínima: cepstro real sobre 4N bins (ln|H| → IFFT → plegado causal → FFT → exp → IFFT), ventana de caída en el último 1/8.
   - Fase lineal: magnitud con fase −πk (centro N/2), IFFT, ventana Tukey en 1/8 de cada extremo.
   - Corrección nula → delta exacta (muestra 0 o N/2).
8. Convolución particionada uniforme (overlap-save, P = 256, como 002): latencia P (mínima) o N/2 + P (lineal).
9. Cambios: rediseño en el hilo de audio en límites de partición, como mucho cada 4 particiones, con fundido de una partición; buffers reservados en prepare (sin reservas de memoria en audio). El cambio de fase se aplica al momento y actualiza la latencia del host.
