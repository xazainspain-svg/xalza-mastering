# Algoritmo — XAZA Multiband Clip

Por canal, todo a la tasa sobremuestreada (fs·N, N = 8/4/2):
1. v = Input·x → sobremuestreo (fase lineal, 64 coeficientes por fase @48 kHz).
2. Reparto LR4 en árbol con compensación pasa-todo (Core MultibandSplitter, diseñado a fs·N): Low + Mid + High = pasa-todo(v).
3. Banda k: y_k = clip(g_k·b_k; c_k, k_n)/g_k (ADAA1). clip = codo cuadrático C¹ de 040: g(t) = t | t − (t−(1−k))²/4k | 1, k = Knee/2, antiderivada exacta.
4. Suma → recorte final (mismo codo, techo Final Ceiling) o camino lineal con la misma latencia (processPlain).
5. Decimación (absorbe los retardos fraccionarios de los dos ADAA) → ×Output.
Latencia = la del sobremuestreador (63 @48 kHz). Continuos suavizados 20 ms en bloques de 32; los cruces se mueven sin reiniciar filtros.
