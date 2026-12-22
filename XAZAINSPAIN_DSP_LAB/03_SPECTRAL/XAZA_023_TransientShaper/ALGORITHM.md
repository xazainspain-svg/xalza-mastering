# Algoritmo (XAZA Transient Shaper 1.0.0)
`DSP/TransientShaperEngine.h`, doble precisión interna, latencia 0.

1. Detector por canal: |x| (opcionalmente tras un paso alto de 2.º orden "Focus"), enlace estéreo hacia el máximo, y **máximo deslizante de 15 ms** (`MovingMin` del Core con signo cambiado). Así un tono estable de ≥ 33 Hz da un nivel sin rizado y un inicio pasa al instante.
2. Tres envolventes sobre ese nivel e:
   - E_fast: subida instantánea, bajada 5 ms.
   - E_slow: subida con constante Attack Time, bajada 5 ms (siempre ≤ E_fast).
   - E_long: subida instantánea, bajada Sustain Time (siempre ≥ E_fast).
3. A = 20·log10(E_fast/E_slow) ≥ 0 solo en inicios; S = 20·log10(E_long/E_fast) ≥ 0 solo en colas. En señal estable A = S = 0. Al ser cocientes, no dependen del nivel absoluto (suelo −140 dBFS).
4. Ganancia (dB) = clamp(attack·A + sustain·S, −Range, +Range). Subidas suavizadas con un polo de 0,1 ms; bajadas inmediatas (un realce de cola nunca cae sobre el inicio siguiente).
5. Salida = seco + mix·(x·g − seco), × salida. Delta = x·g − x. Attack, Sustain, Range, Mix y Output con rampas de 20 ms.
