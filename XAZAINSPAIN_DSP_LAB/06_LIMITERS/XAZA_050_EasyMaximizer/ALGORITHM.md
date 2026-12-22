# Algoritmo — XAZA Easy Maximizer

Por canal, u = x · dB(0,15 · Loudness%):
1. Wide: M/S, lado × dB(3 · Loudness), medio intacto.
2. De-ess: división LR4 a 5 kHz. Detector: envolvente de la banda alta frente a la envolvente de la banda baja pasada además por un paso bajo de 2.º orden a 2,5 kHz (deja fuera la falda del cruce). Si la alta supera a la baja, la alta se multiplica por baja/alta (mínimo −12 dB). Envolventes: seguidores de pico ataque 1 ms, release 60 ms, enlazados entre canales.
3. Limitador: dos ganancias de lookahead en paralelo, corta (0,5 ms, Punch) y larga (5 ms, resto); la corta lee u retardada 4,5 ms para alinearse. y = g · u retardada 5 ms ⇒ |y| ≤ techo exacto. Release por estilo: 200/40/80/200/150 ms. Link 100 %.
Ganancia de lookahead (como 045–049): gd = min(1, techo/|d|); gm = mínimo de gd en L+1 muestras; gr = min(gm, 1 + aR(gr[n−1] − 1)); g = media de gr en L muestras.
Delta = u retardada − y. Sonoridad: LoudnessMeter del Core sobre la salida. Loudness y techo suavizados 20 ms en bloques de 32.
