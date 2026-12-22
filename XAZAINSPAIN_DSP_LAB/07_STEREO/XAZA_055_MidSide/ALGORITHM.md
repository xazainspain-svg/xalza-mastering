# Algoritmo (XAZA Mid Side 1.0.0)
`DSP/MidSideEngine.h`, doble precisión interna, sin asignación en `process()`, latencia 0.

1. **Matriz de entrada** 2×2 (rampa lineal 20 ms por coeficiente) = codificación × (swap, polaridad). Entrada L/R: M = (L+R)/2, S = (L−R)/2; entrada M/S: M = L, S = R.
2. **Ganancias**: M × g_mid; S × g_side × width (rampas lineales).
3. **Mono Bass**: cruce Linkwitz-Riley de 4.º orden (`LR4Crossover` del Core) en M y en S. Camino procesado: M → bajo + alto (= pasa-todo de 2.º orden, módulo 1), S → solo alto. Mezcla k (0→1 en 20 ms) entre camino directo y procesado. Como M y S comparten el mismo pasa-todo por encima del corte, la relación de fase M/S (la imagen) se conserva; por debajo, el Side desaparece con pendiente de 24 dB/oct. Cambios de frecuencia suavizados en escala logarítmica (30 ms, cada 32 muestras).
4. **Matriz de salida** 2×2: Stereo (L = M+S, R = M−S), Mid (L = R = M), Side (L = R = S) o salida M/S (L = M, R = S), multiplicada por el balance (lado opuesto 1 − |b|). Ganancia de salida.
5. **Neutro exacto**: si todos los objetivos son neutros y no hay rampas, se devuelve la entrada sin tocar.
6. **Medidores** (salida, promedio exponencial 300 ms): correlación ⟨LR⟩/√(⟨L²⟩⟨R²⟩), energía M = (LL+RR+2LR)/4, S = (LL+RR−2LR)/4, suma mono = M / ((LL+RR)/2), balance (RR−LL)/(RR+LL). Goniómetro: anillo lock-free de 4096 muestras.
7. Muestras no finitas se tratan como 0 (los filtros no quedan envenenados).
