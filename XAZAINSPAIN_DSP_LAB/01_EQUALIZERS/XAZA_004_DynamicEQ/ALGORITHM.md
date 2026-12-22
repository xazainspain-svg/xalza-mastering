# ALGORITHM — XAZA Dynamic EQ

- Bandas: prototipos analógicos con ajuste de magnitud (Core `MatchedFilter`), campana de corte = inversa exacta de la de realce, cortes Butterworth 12–48 dB/oct. Banda con ganancia total 0: no se procesa (paso exacto).
- Detector por banda dinámica: campana → paso banda bilineal en (f, Q) con 0 dB en f; estantería grave → paso bajo en f; aguda → paso alto en f (Q 0,707). Media cuadrática de un polo, 5 ms, por muestra; nivel = 10·log10 (RMS en dB). Stereo: el mayor de L y R; Mid: (L+R)/2; Side: (L−R)/2.
- Desplazamiento objetivo = signo(Range) · min(|Range|, −compressorGainDb(nivel, Threshold, Ratio, rodilla 6 dB)) (Core). Se suaviza cada 32 muestras con un polo: Attack si |desplazamiento| crece, Release si baja.
- Ganancia de la banda = estática + desplazamiento; coeficientes rediseñados cada 32 muestras cuando algo cambia (bloques del host irrelevantes).
- Procesado L/R mientras ninguna banda sea Mid/Side; con alguna, M/S (M = (L+R)/2, S = (L−R)/2). Valores continuos suavizados 20 ms. Latencia 0.
