# ALGORITHM — XAZA PRECISION CLIP

Código: `DSP/PrecisionClipEngine.h` (motor sin dependencias de framework) sobre XazaDSP Core.

## Flujo de señal (por muestra, canales estéreo o mono)

```
entrada ─ sanitize (NaN/Inf→0) ─ ×drive ─┬─────────────── retardo L_os ───────────────┐ (seco "driven")
                                          │                                             │
                                  [M/S encode opcional]                                 │
                                          │                                             │
                        sobremuestreo FIR fase lineal ×F (F = 1,2,4,8,16)                │
                                          │                                             │
                         v = u/T ; y = T·ADAA(curva)(v)   (T = techo)                    │
                                          │                                             │
                        decimación FIR fase lineal ×F (compensa el retardo del ADAA)     │
                                          │                                             │
                                  [M/S decode opcional]                                 │
                                          │                                             │
                    wet = seco + DCblock_2Hz(wet − seco)   ← solo la distorsión pierde la CC
                                          │                                             │
                    delta ? (wet − seco) : seco + mix·(wet − seco)   ◄──────────────────┘
                                          │
                                 × salida (y −drive si Gain Match)
                                          │
                guardián TP etapa 1: detector 8x (96 taps) + limitador lookahead 1 ms
                guardián TP etapa 2: detector 8x (96 taps) + limitador lookahead 0,5 ms
                                          │
                                        salida
```

## Curvas (normalizadas, f(0)=0, f'(0)=1, |f|≤1) y antiderivadas F (para ADAA)
| Curva | f(x) | F(x) |
|---|---|---|
| Hard | clamp(x,−1,1) | x²/2 (|x|≤1); |x|−½ |
| Knee (k) | lineal hasta 1−k; parábola hasta 1+k; 1 | x²/2; x²/2 − (|x|−c)³/(12k); ½(1+k)² − ⅔k² + (|x|−1−k) |
| Cubic | x − 4x³/27 (|x|<1,5); ±1 | x²/2 − x⁴/27; |x| − 0,5625 |
| Tanh | tanh x | ln cosh x |
| Sigmoid | x/√(1+x²) | √(1+x²) − 1 |

Asimetría a∈[0,1]: semiciclo negativo f₋ = (1−a)·f + a·Sigmoid (F igual de lineal). Mantiene |y|≤T en ambos lados (el techo se respeta) y añade armónicos pares. La CC resultante se elimina solo de la componente de distorsión (paso alto 2 Hz sobre wet − seco), así la ruta lineal no recibe desfase de baja frecuencia.

## Antialiasing
1. **Sobremuestreo FIR de fase lineal** (`xaza::dsp::Oversampler`), polifásico, sinc con ventana de Kaiser:
   - ≤ 48 kHz: 128 taps/fase, β = 12, corte 0,95·Nyquist → plano ±0,03 dB hasta 20 kHz, ≥ 65 dB de rechazo en Nyquist.
   - ≥ 88,2 kHz: corte 24 kHz, taps ∝ tasa (64 a 96 kHz). Se elimina la octava inaudible donde el recorte genera los picos entre muestras más grandes (D-006).
   - Latencia entera = taps − 1 y **la misma para todos los factores** (cambiar el sobremuestreo no cambia la latencia del host).
2. **ADAA de primer orden**: y[n] = (F(x[n]) − F(x[n−1]))/(x[n] − x[n−1]); si |Δx| < 1e−5 se evalúa f en el punto medio. Su parte lineal es un promedio de media muestra (respuesta cos(ω/2)); un ecualizador FIR simétrico ajustado minimax con ganancia CC unitaria lo compensa: 3 taps (≥4x, error ≤ 0,01 dB) o 7 taps (2x, ≤ 0,003 dB hasta 20 kHz a 44,1 kHz). El retardo fraccional (1,5 o 3,5 muestras sobremuestreadas) se absorbe en el núcleo de decimación (`downShift`). A 1x el ADAA no se usa (la pérdida de agudos no se puede corregir con un filtro corto; D-005).

## Guardián de true peak
`LookaheadLimiter` del Core, con garantía demostrable sobre su detector:
gd[n] = min(1, techo/d[n]); gm = mínimo móvil de L+1 muestras; release exponencial hacia 1; g = media móvil de L muestras. Cada término promediado es ≤ gd[n−L], así que la salida retardada L nunca supera el techo **en el detector**. El detector es el máximo de la reconstrucción 8x (Kaiser 96 taps) de los dos intervalos alrededor de cada muestra. Dos etapas en serie; margen interno de 0,10 dB (D-007) porque el detector finito y la modulación de ganancia dejan un residuo de hasta +0,06 dB frente a la reconstrucción ideal (medido).

## Suavizado y tiempo real
Todos los parámetros continuos usan rampas lineales de 20 ms (ganancias en dB). Cambios de rodilla/asimetría refrescan el F(x[n−1]) cacheado del ADAA en cada muestra de la rampa (sin glitch del cociente). Sin asignaciones ni bloqueos en `process()` (bloques mayores que `maxBlock` se trocean); `ScopedNoDenormals` (FTZ/DAZ) en x86. Salida idéntica bit a bit con cualquier tamaño de bloque (probado).

## Latencia total (muestras)
(taps − 1) + 2 × (48 + lookahead). A 48 kHz: 127 + (48+48) + (48+24) = 295. A 96 kHz: 63 + (24+96) + (24+48) = 255. Se informa al host con `setLatencySamples`; el bypass del host está compensado (dry retardado + fundido de 20 ms).

## Medidores
Pico de entrada (tras drive), true peak de salida (8x), profundidad de recorte (mínimo |wet|/|seco|), % de muestras sobremuestreadas en zona de recorte, reducción del guardián, e historial de profundidad (~60 puntos/s) para la interfaz.
