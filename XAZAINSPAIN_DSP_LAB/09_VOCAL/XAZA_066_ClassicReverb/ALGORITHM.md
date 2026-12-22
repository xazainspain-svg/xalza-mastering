# Algoritmo — XAZA Classic Reverb

- Entrada mono (L+R)/2 → **predelay** → (Colour: paso bajo de ancho de banda) → **reflexiones tempranas** (6 tomas por lado según modo, escaladas por Size; Plate sin tomas) y **difusión** (4 pasa-todo en serie, coef. 0,6–0,78 según modo).
- **FDN de 8 líneas** con matriz de Householder (I − 2/N·11ᵀ, ortogonal). Longitudes por modo (5–82 ms) × Size. Cada línea: lectura fraccional Hermite con modulación senoidal (fase y velocidad distintas por línea), ganancia en dos bandas por estantería de 1.er orden a 500 Hz: alta gHi = 10^(−3L/(fs·RT60)), baja gLo con RT60·BassMult; después paso bajo de 1.er orden (High Cut) salvo a 20 kHz.
- Salidas L/R = filas de Hadamard sobre las líneas (decorrelación), balance temprano/tardío, Low Cut, Colour, Width por M/S. Mix lineal; Mix 0 = entrada exacta.
- El gráfico de RT60 evalúa |g(f)| de cada línea con esos mismos filtros y promedia −3L/(fs·log10|g|).
