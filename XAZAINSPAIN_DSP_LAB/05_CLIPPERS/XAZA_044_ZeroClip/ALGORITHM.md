# Algoritmo — XAZA Zero Clip

Por canal, u = Input·x, c = Ceiling, s = curva (s(0)=0, s'(0)=1, |s| ≤ 1):
- **Off**: w = c·s(u/c). Sin estado, latencia 0.
- **2x/4x/8x**: u → 1–3 etapas de semibanda IIR (subida) → c·s(·/c) → mismas etapas (bajada) → w.
  Semibanda polifásica: dos cadenas de pasa-todo de 1.er orden, H(z) = ½[A0(z²) + z⁻¹A1(z²)], coeficientes
  elípticos de forma cerrada (Valenzuela y Constantinides, 1983; implementación propia, DSP/IirHalfband.h).
  Etapa 1: 10 coeficientes, transición 0,0417 (−125,7 dB); etapa 2: 6, 0,14 (−121,1 dB); etapa 3: 4, 0,19 (−97,1 dB).
  Latencia comunicada = retardo a 1 kHz medido en prepare() y redondeado. Cambiar el modo reinicia los filtros y avisa al host.
- u_a = u por la misma cadena sin curva, para que Delta (w − u_a) y Mix (u_a + mix·(w − u_a)) estén alineados.
- Salida ×Output (÷Input con Gain Match). Continuos suavizados 20 ms en bloques de 32.
