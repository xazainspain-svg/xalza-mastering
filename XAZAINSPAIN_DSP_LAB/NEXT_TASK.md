# Next task

**059 — Analizador de espectro** (08_ANALYSIS), plugin independiente (referencia funcional: catálogo 059).

Alcance v1.0 (propuesta): paso de señal intacto (latencia 0); FFT 4096–32768 con ventana Hann y solapamiento, promediado (tiempo) y suavizado fraccional de octava (1/3 … 1/24), pendiente de visualización (0 / 3 / 4,5 dB/oct), modos L/R/M/S/Max, retención de picos, curva promedio de larga duración y comparación congelada; lectura de frecuencia/nivel bajo el cursor.
Tests: paso bit a bit; un seno de amplitud A a f se muestra en f (±1 bin) y a A dBFS (±0,1 dB, corrección de ventana); ruido rosa con pendiente 3 dB/oct aparece plano (±0,5 dB por tercio); bloques.

Después (orden propuesto): 057 comparador A/B, compresores 016–020/012–014, EQ 003–009, saturación 029–038, vocal/efectos 061–075, 076 suite.

Abierto: pruebas en DAW (K-001); fase lineal 001 (K-008); latencia 045 (K-013); THD 011 pico (K-015); CPU 8x de 031 (K-016); 024 profundidad con tablas ISO 226 (HIPÓTESIS actual).
