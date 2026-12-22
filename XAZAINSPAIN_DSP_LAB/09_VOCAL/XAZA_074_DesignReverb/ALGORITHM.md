# Algoritmo — XAZA Design Reverb

1. Curva objetivo: ln RT(f) = ln Decay + ln(Low×)·1/(1+(f/fL)²) + ln(Mid×)·exp(−½·log2(f/fM)²) + ln(High×)·1/(1+(fH/f)²).
2. Cada línea i (L_i muestras) debe perder A_i(f) = −60·L_i/(fs·RT(f)) dB por vuelta. Filtros: estantería baja 46 Hz, campanas Q 1 en 62,5…8000 Hz, estantería alta 11,3 kHz. Matriz de interacción B (respuesta en dB en los 10 centros por dB de ganancia, prototipo −6 dB); g = B⁻¹·A_i; dos correcciones con las respuestas exactas. Escala global para que el máximo en una rejilla de 161 frecuencias sea ≤ −0,05 dB.
3. Red: entrada mono → predelay → 4 pasa-todo de difusión → inyección con signos en 8 líneas (31,3…71,3 ms × Space) leídas con interpolador pasa-todo y modulación senoidal lenta → EQ de atenuación → Hadamard 8×8 ortonormal → realimentación.
4. Salida: L y R como combinaciones ortogonales de las 8 líneas, paso alto/bajo opcionales, M/S Width, Mix.
5. Freeze: sin EQ de atenuación (Hadamard y pasa-todo conservan la energía) y entrada a 0.
