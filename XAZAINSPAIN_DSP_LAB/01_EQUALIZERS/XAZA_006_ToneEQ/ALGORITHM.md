# ALGORITHM — XAZA Tone EQ

- Una sección por banda, biquad de magnitud ajustada (Core `MatchedFilter`); campana de corte = inversa exacta de la de realce. Banda a 0 dB: no se procesa.
- Ancho en octavas N → Q = √(2^N)/(2^N − 1). Broad: Q·(0,4 + 0,6·min(1, |g|/12)).
- Estanterías: Clean Q 0,707; Contour Q 1,0; Broad de 1.er orden H = (s + √G)/(s + 1/√G) (grave) y su simétrica (aguda).
- Rutas: si alguna banda activa es Mid o Side, todo se procesa en M/S (M = (L+R)/2, S = (L−R)/2; bandas Stereo en ambos); si no, en L/R.
- Auto gain = −10·log10(media de |H|² en puntos de 1/6 de octava de 20 Hz a 20 kHz), con Mid y Side promediados cuando hay rutas: deja igual la potencia de un ruido rosa en esa banda. Se recalcula solo cuando cambia la curva.
- Ganancia, frecuencia, ancho y salida se deslizan 20 ms; la ganancia total de salida (auto gain + output) se desliza igual. Coeficientes cada 32 muestras. Latencia 0.
