# Next task

**026 — De-esser** (03_SPECTRAL), plugin independiente (referencia funcional: catálogo 026, ver CATALOGUE.md).

Base: VD1/DE-ESS de la colección XAZA (plugins/) portados a XazaDSP Core. Alcance v1.0: detección por banda (paso banda / paso alto con frecuencia ajustable), modos Wide / Split, umbral relativo (independiente del nivel) y absoluto, rango, lookahead opcional (latencia fija), link, M/S, listen (sidechain) y delta.
Tests: sibilancia sintética reducida X dB medidos; voz sin sibilancia intacta; latencia exacta; split no toca por debajo del corte; independencia de bloque.

Después (resto del catálogo, orden propuesto): 027 ducking espectral por sidechain, 024 modelado tonal adaptativo, 053/054/056 estéreo, 059 analizador, 057 comparador A/B, compresores 016–020/012–014, EQ 003–009, saturación 029–038, vocal/efectos 061–075, 076 suite.

Abierto: pruebas en DAW (K-001); fase lineal 001 (K-008); latencia 045 (K-013); THD 011 pico (K-015); CPU 8x de 031 (K-016).
