# Algoritmo (XAZA Multiband Comp 1.0.0)
`DSP/MultibandCompEngine.h`, doble precisión interna, latencia 0.

1. (Opcional) codificación M/S: M = (L+R)/2, S = (L−R)/2.
2. División en 2–4 bandas con `MultibandSplitter` del Core (LR4 + pasa-todos de compensación): la suma de bandas es un pasa-todo de la entrada (módulo plano). Cruces ordenados, separación mínima ×1,26 (1/3 oct), movimiento suavizado en escala logarítmica (30 ms, cada 32 muestras).
3. Por banda y canal: detector = pico instantáneo ↔ RMS de 10 ms calibrado en seno (RMS·√2); enlace estéreo hacia el máximo (Link); computador de ganancia con rodilla suave (Giannoulis, Massberg y Reiss, JAES 2012, `compressorGainDb` del Core); suavizado ataque/release en dB con coeficientes de un polo; ganancia × makeup × ganancia de solo.
4. Suma de bandas, decodificación M/S, mezcla paralela contra la suma de las bandas secas (misma fase), ganancia de salida. Delta = Σ(banda comprimida − banda seca), sin makeup.
5. Umbral, ratio (como 1/ratio), makeup, rodilla, mix, salida y solo con rampas de 20 ms. Banda Off = umbral 0 dB y ratio 1 (sin compresión, misma fase). Entradas no finitas → 0.
