# ALGORITHM — XAZA Program EQ

- Cuatro secciones en serie, biquads de magnitud ajustada (Core `MatchedFilter`):
  - Low Boost: estantería grave de 2.º orden en f, Q 1,0, ganancia 1,35 × knob dB.
  - Low Atten: estantería grave de 1.er orden H = (s + √G)/(s + 1/√G) en f, ganancia −1,75 × knob dB. Mismo codo y distinta pendiente: juntas dan joroba debajo y valle encima.
  - High Boost: campana en f, Q = 2,5·(0,16)^(bandwidth/10), ganancia 1,6 × knob dB.
  - High Atten: estantería aguda de 1.er orden en f, −1,6 × knob dB.
- Las frecuencias por pasos se guardan como valores continuos que se deslizan 20 ms, igual que las ganancias; coeficientes cada 32 muestras. Sección a 0: fuera del cálculo. Estéreo enlazado. Latencia 0.
