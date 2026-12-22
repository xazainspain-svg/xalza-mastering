# ALGORITHM — XAZA Twin Drive

- Por canal: uE = focoE(x), uO = focoO(x) (biquad paso bajo 1 kHz / ninguno / paso alto 2 kHz, Q 0,707).
- Par: rE(u) = (√(1 + (dE·u)²) − 1) / dE — función par → solo armónicos pares; ≈ dE·u²/2 en pequeña señal, ≈ |u| en señal fuerte. Antiderivada: (z√(1+z²) + asinh z)/(2dE²) − u/dE, z = dE·u.
- Impar: rO(u) = tanh(dO·u)/dO − u — función impar → solo impares, compresiva. Antiderivada: logCosh(dO·u)/dO² − u²/2.
- y = retardo(x) + DCblock(↓N(mixE·ADAA1(rE)(↑N uE) + mixO·ADAA1(rO)(↑N uO))). N = 8 / 4 / 2 (≥ 352,8 kHz internos); filtro polifásico Kaiser-sinc de fase lineal (Core) con downShift = retardo de ADAA; latencia 63 @48 kHz.
- Fórmulas de pequeña señal (z = d·A): H2 = mix·z/4·(1 − z²/4); H3 = mix·z²/12·(1 − z²/2)/(1 − mix·z²/4).
- Parámetros deslizados 20 ms, actualizados cada 32 muestras.
