# Next task

**022 — Procesador tonal adaptativo** (03_SPECTRAL), plugin independiente.

Idea (propuesta, original): ecualización dinámica de banda ancha que acerca el balance tonal promedio a una curva objetivo (rosa con pendiente ajustable, o perfil propio), con tiempos lentos, límites de corte/realce, preservación de transitorios y vista de curva aplicada. Base: STFT/curvas de 021 y LoudnessMeter del Core.
Tests: señal ya en la curva objetivo casi intacta; desequilibrio sintético corregido X dB medidos; límites respetados; latencia exacta; independencia de bloque.

Abierto: pruebas en DAW (K-001); fase lineal 001 (K-008); latencia 045 (K-013); THD 011 pico (K-015); CPU 8x de 031 (K-016).
