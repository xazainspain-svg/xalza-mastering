# Algoritmo (XAZA Master Suite 1.0.0)
`DSP/MasterSuiteEngine.h`. Sin asignación de memoria en process(); trozos internos de 256 muestras.

1. Orden: módulos colocados en orden de ranura (primera aparición), después los no colocados (apagados). Así cada módulo está siempre una vez en la cadena y la latencia total L = Σ latencias es constante.
2. Envoltorio por módulo: d = entrada retardada por la latencia del módulo; salida = d + m·(módulo(x) − d), m ∈ [0, 1] con deslizamiento lineal de 20 ms. m exactamente 0 → d (bit a bit); m exactamente 1 → salida del módulo. El módulo procesa siempre (su estado está al día al encenderlo).
3. Cambio de orden: rampa de la salida a 0 en 5 ms, cambio de orden (los estados siguen), rampa a 1 en 5 ms.
4. Salida × Output (deslizamiento 20 ms); medidor 058 sobre la salida final (no modifica el audio).
5. Parámetros expuestos: selección curada de cada motor; el resto queda en sus valores por defecto (p. ej. compresor con detector RMS, multibanda de 3 bandas, imagen sin «widen»).
