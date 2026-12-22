# Next task

**027 — Ducking espectral por sidechain** (03_SPECTRAL), plugin independiente (referencia funcional: catálogo 027).

Alcance v1.0 (propuesta): entrada sidechain externa; STFT; en cada banda (tercios o bins agrupados) se reduce la señal principal según la energía del sidechain en esa banda (amount, rango, ataque/release, región Low/High, resolución), mix, delta; latencia N fija.
Tests: sin sidechain la salida = entrada retrasada; tono en el sidechain reduce solo esa zona de la principal; sin señal principal no hay artefactos; latencia exacta; bloques.

Después (resto del catálogo, orden propuesto): 024 modelado tonal adaptativo, 053/054/056 estéreo, 059 analizador, 057 comparador A/B, compresores 016–020/012–014, EQ 003–009, saturación 029–038, vocal/efectos 061–075, 076 suite.

Abierto: pruebas en DAW (K-001); fase lineal 001 (K-008); latencia 045 (K-013); THD 011 pico (K-015); CPU 8x de 031 (K-016).
