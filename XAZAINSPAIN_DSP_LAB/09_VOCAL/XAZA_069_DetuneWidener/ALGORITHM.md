# Algoritmo — XAZA Detune Widener

- Entrada de voces: (L+R)/2 → paso alto RBJ 2.º orden (Focus; ≤ 20,5 Hz = apagado) → línea de retardo compartida.
- Cada voz = desplazador Doppler de dos tomas: fase p avanza (1 − r)/W por muestra (r = 2^(cents/1200), W = 20 ms); tomas en base + p·W y base + ((p + 0,5) mod 1)·W con pesos sin(πp) y sin(π(p+0,5)) (suma de potencias = 1). Lectura Hermite cúbica. A 0 cents la voz es un retardo puro de base + W/2.
- Fixed: L = +cents, R = −cents. Spread: además voz L a −cents/2 y voz R a +cents/2, 7,3 ms más tarde, mezcla ·0,7071. Drift: cents·(0,4 + 1,2·u(t)), u = interpolación coseno entre objetivos aleatorios (LCG) cada 4 s.
- Width por M/S sobre las voces; salida = seco·(1 − Mix) + voces·Mix.
