# Algoritmo — XAZA Dense Reverb

- **Tempranas**: modelo de fuentes imagen de una sala rectangular por espacio (Studio 7×5×3 m, Hall 32×22×14, Cathedral 55×26×24, Chamber 14×9×6, × Size). Fuente en (0,35·Lx, 0,55·Ly, 1,6 m), oyente en (0,65·Lx, 0,45·Ly, 1,6 m), oídos ±0,085 m. Órdenes 1–2; ganancia = factor de pared^orden · d0/d; sombra de cabeza ±0,3·azimut; paso bajo de aire 9000/Size Hz. Imagen por eje: n par → n·L + s; n impar → (n+1)·L − s.
- **Cola**: predelay → 6 pasa-todo de difusión (g = 0,75·Diffusion) → FDN de 16 líneas con matriz de Householder. Longitud = base del espacio (9/31/47/17 ms) × reparto 1,0–2,4 × Size.
- Lectura fraccional con interpolador pasa-todo de 1.er orden (magnitud plana: la modulación no quita agudos) y modulación aleatoria suavizada (nuevo objetivo cada 1024 muestras, profundidad 0,0015·fs·Mod).
- Decaimiento en tres bandas por línea: o = gM·y + (gL − gM)·LP_low(y) + (gH − gM)·(y − LP_high(y)); g = 10^(−3L/(fs·RT60_banda)).
- Salidas L/R por signos de bits del índice de línea, escala 0,25; Width por M/S; Mix lineal (0 = entrada exacta).
- El gráfico de RT60 evalúa esos mismos filtros (rt60At).
