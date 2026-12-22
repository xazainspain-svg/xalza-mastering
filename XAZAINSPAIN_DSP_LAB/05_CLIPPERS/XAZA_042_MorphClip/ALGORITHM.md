# Algoritmo — XAZA Morph Clip

1. Stereo: a = L, b = R. Mid/Side: a = (L+R)/2, b = (L−R)/2.
2. Cada uno: ×Drive → sobremuestreo 8x/4x/2x (fase lineal, 64 coeficientes por fase @48 kHz) → ADAA1 de c·s_h(u/c) → decimación.
   s_h(t) = (1−h)·tanh t + h·clamp(t, −1, 1);  S_h(t) = (1−h)·ln cosh t + h·(t²/2 si |t| ≤ 1, |t| − ½ si no).  h = Morph, c = Ceiling.
3. Decodificación (M/S: L = a+b, R = a−b) → w.
4. wet = w·(Gain Match ? 1/Drive : 1); Delta: wet = (w − Drive·x_d)·(igual).  y = (x_d + Mix (wet − x_d))·Output.
Latencia = la del sobremuestreador (63 @48 kHz). Continuos suavizados 20 ms en bloques de 32; cambiar Stereo/M-S reinicia el estado del sobremuestreador.
