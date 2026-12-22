# Algoritmo (XAZA Adaptive Tone 1.0.0)
`DSP/AdaptiveToneEngine.h`, doble precisión interna, latencia 0.

1. Forma: estantería baja (Q 0,707), campana (Q 0,8) y estantería alta (Q 0,707) en serie, diseño RBJ del Core (`designBiquad`), fase mínima.
2. Detector: media cuadrática de la señal media (L+R)/2 con un polo de constante Speed; nivel en dBFS RMS (un seno a fondo de escala = −3 dB). Arranca en el nivel de referencia (sin salto al empezar).
3. Déficit d = clamp(Reference − nivel, 0, 30) dB. Profundidad k = (1 − Adapt) + Adapt·min(d/20, 1,5).
4. Ganancias = Amount·{Body, Presence, Air}·k, recalculadas cada 32 muestras absolutas (independiente del tamaño de bloque) con un deslizamiento de 20 ms; si el objetivo es 0 y el residuo < 1e-4 dB se fija a 0.
5. Con las tres ganancias exactamente 0 no se filtra: salida = entrada (bit a bit).
6. Level Comp = −10·log10(media de |H|² en 64 puntos logarítmicos 20 Hz–20 kHz): ganancia de potencia del ruido rosa ideal en esa banda.
7. Salida = seco + Mix·(procesado − seco), × Output. Delta = procesado − seco.
