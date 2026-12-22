# Next task

**015 — Compresor de precisión con estilos** (02_COMPRESSORS), plugin independiente (referencia funcional: catálogo 015; sin copiar código, aspecto, marca, nombres de estilos ni presets).

Alcance v1.0 (propuesta): compresor de precisión con varios estilos de comportamiento seleccionables (p. ej. limpio, bus, vocal, graves, punch, óptico) que cambian detector, rodilla y forma de la balística; umbral, ratio, rodilla, rango, ataque, release, lookahead opcional, sidechain con filtros HPF/LPF y escucha, Mix, auto-gain opcional, visualización de entrada/salida/reducción. Base posible: motor VCA guardado en /tmp/keep_vca_019.
Tests: curvas por estilo; rango; lookahead (latencia exacta y pico atrapado); filtros de sidechain; auto-gain; Mix 0; bloques.

Después (orden propuesto): EQ 003–010, saturación 029–038, clipping 040–044, limitación 046–052, vocal/efectos 061–075, 076 suite. Consultar siempre CATALOGUE.md para la función de cada número.

Abierto: pruebas en DAW (K-001); fase lineal 001 (K-008); latencia 045 (K-013); THD 011 pico (K-015); CPU 8x de 031 (K-016); 024 profundidad con tablas ISO 226 (HIPÓTESIS actual).
