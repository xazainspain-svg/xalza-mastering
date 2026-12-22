# Algoritmo (XAZA Transparent Comp 1.0.0)
Todo en `DSP/TransparentCompEngine.h` (C++20, sin JUCE, sin asignación en el hilo de audio).

Por muestra:
1. Parámetros suavizados (umbral, ratio, rodilla, makeup, salida, mix) → sin clics al automatizar.
2. Mid/Side opcional: M = (L+R)/√2, S = (L−R)/√2 (decodificación inversa exacta).
3. Detector: HPF biquad de 2.º orden opcional (RBJ) solo en la cadena lateral; media cuadrática de un polo con τ = 10 ms; nivel = |s| + RMS·(√ms − |s|) en dB.
4. Link: nivel de cada canal desplazado hacia el máximo de los canales según Link.
5. Curva estática (Giannoulis/Massberg/Reiss 2012, rodilla cuadrática): gc = ganancia en dB.
6. Suavizado de ganancia en dominio dB, branching: y = gc + a·(y − gc) con a = ataque si gc < y, si no release; a = exp(−1/(τ·fs)).
7. Auto Release: segundo suavizador lento (ataque y release = 5× release). g = y + Auto·(min(y, y_lento) − y). Una reducción sostenida arrastra al lento, que mantiene la ganancia baja y se recupera despacio; un pico corto no llega a mover el lento y vuelve a la velocidad normal.
8. Salida: x·10^(g/20)·makeup; Delta = x·10^(g/20) − x. Mix con la señal seca sin retardo (latencia 0). Salida ×Output.

Auto Makeup = −½·(ganancia estática a 0 dBFS): compensa la mitad de la reducción teórica de un pico a fondo de escala (criterio conservador; no es igualación de loudness).
