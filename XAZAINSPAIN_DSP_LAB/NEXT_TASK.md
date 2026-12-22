# Next task

**016 — Compresor FET** (02_COMPRESSORS), plugin independiente (referencia funcional: catálogo 016; sin copiar circuito, aspecto ni marca).

Alcance v1.0 (propuesta): compresor rápido de carácter: Input / Output (el umbral es fijo y se empuja con Input), ratios 4 / 8 / 12 / 20 y modo "todos" (curva con rodilla y sobrepaso propio, documentado como diseño original), ataque 20 µs–800 µs y release 50 ms–1,1 s continuos, saturación suave opcional antes de la salida con sobremuestreo (ADAA del Core), Mix, medidor GR / entrada / salida.
Tests: curva estática por ratio (±0,05 dB) y del modo todos frente a su fórmula; tiempos medidos (63 %); THD de la saturación medida y alias por debajo de −90 dB; paso exacto con saturación off y por debajo del umbral; bloques.

Después (orden propuesto): compresores 017–019 y 012–014, EQ 003–009, saturación 029–038, vocal/efectos 061–075, 076 suite.

Abierto: pruebas en DAW (K-001); fase lineal 001 (K-008); latencia 045 (K-013); THD 011 pico (K-015); CPU 8x de 031 (K-016); 024 profundidad con tablas ISO 226 (HIPÓTESIS actual).
