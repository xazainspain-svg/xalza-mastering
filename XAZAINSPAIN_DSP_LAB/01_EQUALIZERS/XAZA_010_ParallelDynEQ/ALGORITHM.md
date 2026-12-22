# ALGORITHM — XAZA Parallel Dyn EQ

- Señal: x → cortes Low/High Cut en serie (Butterworth de magnitud ajustada) → red paralela → compresor → salida.
- Red paralela: y = x + Σ (G_k − 1)·F_k(x). F_k: Bell = paso banda bilineal (0 dB y fase 0 en f → ganancia exacta en f); Low Shelf = paso bajo de 2.º orden (Q); High Shelf = paso alto de 2.º orden (Q).
- G_k = 10^((estática + dinámica)/20). El multiplicador (G_k − 1) se recalcula cada 32 muestras y se interpola linealmente muestra a muestra; los filtros solo se rediseñan si cambian f, Q o el tipo.
- Detector por banda: F_k sobre la entrada (o sobre el sidechain externo con un filtro igual), media cuadrática 5 ms; offset = signo(Range)·min(|Range|, −compressorGainDb(nivel, umbral, ratio, rodilla 6 dB)), ataque/release de un polo en dB.
- Solo: salida = Σ F_k(x) de las bandas en solo. Compresor: media cuadrática 5 ms de max(L², R²), curva con rodilla 6 dB, ataque/release en dB, ganancia interpolada por muestra.
- Rutas Stereo / Mid / Side por banda (M/S en todo el plugin si alguna banda lo usa). Latencia 0.
