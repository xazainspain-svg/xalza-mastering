# IMPROVEMENTS — XAZA PRECISION CLIP

Formato por limitación: problema · origen · evidencia · alternativa · implementación · prueba · resultado · compromiso.
Solo defectos objetivos medibles; las preferencias sonoras no se tratan como defectos.

## I-1 Overshoot de true peak tras recortar (RESUELTO)
- **Problema:** el recorte respeta el techo en muestras sobremuestreadas, pero tras decimar aparecen picos entre muestras.
- **Origen:** la señal recortada tiene espectro ancho; la reconstrucción limitada en banda produce Gibbs.
- **Evidencia (MEDIDO):** ruido blanco, Hard, +18 dB, 8x, techo −1 dBFS: pico de muestra **+3,44 dBFS** sin guardián.
- **Alternativa:** limitador lookahead con detector de true peak y garantía demostrable (`LookaheadLimiter`).
- **Implementación:** 2 etapas, detector 8x/96 taps, margen 0,10 dB.
- **Prueba:** `[ceiling]` (5 curvas × 3 factores × 2 asimetrías × 4 tasas) y `true_peak.csv` (6 señales × 3 drives), referencia de 4097 taps.
- **Resultado:** peor caso −0,97 dBTP antes del margen; con margen todo ≤ −1,00 dBTP (TEST_REPORT §5).
- **Compromiso:** +L de latencia (≈ 3,5 ms a 48 kHz en total) y 0,10 dB de margen.

## I-2 Picos entre muestras por contenido cerca de Nyquist (RESUELTO)
- **Problema:** con el decimador original (corte = Nyquist, 64 taps) el guardián dejaba +0,25..+0,45 dB.
- **Origen:** el filtro dejaba pasar −6 dB en Nyquist y solo −25 dB a 1,05·Nyquist: aliasing y energía en el último 5 % de banda, donde cualquier detector finito subestima.
- **Evidencia (MEDIDO):** 96 kHz, ruido rosa: −0,74 dBTP con techo −1 (antes); análisis espectral: −20 dB de la energía entre 44 y 48 kHz.
- **Alternativa / implementación:** decimador 128 taps β 12 corte 0,95·Nyquist (≤ 48 kHz) y corte a 24 kHz en tasas altas.
- **Resultado:** residuo +0,06 dB (48 k) / +0,02 dB (96 k) / +0,005 dB (192 k) antes del margen.
- **Compromiso:** la ruta húmeda queda limitada a 0,95·Nyquist (22,8 kHz a 48 kHz) o a 24 kHz en tasas altas. Inaudible; el nulo de banda completa con ruido rosa refleja esa banda (TEST_REPORT §4).

## I-3 Pérdida de agudos del ADAA a 2x (RESUELTO)
- **Evidencia (MEDIDO):** corrector de 3 taps a 2x: −0,36 dB a 18 kHz (48 k).
- **Implementación:** corrector minimax de 7 taps a 2x (≤ 0,003 dB hasta 20 kHz), 3 taps reajustado a ≥ 4x (≤ 0,01 dB).
- **Prueba:** `Oversampler: ... identity through ADAA(linear)` (todas las combinaciones).

## I-4 Coste de CPU (RESUELTO)
- **Evidencia (MEDIDO):** 15 % de un núcleo a 8x/48 kHz con el producto escalar escalar.
- **Implementación:** `dot()` con 8 sumas parciales (SIMD sin -ffast-math, orden fijo → resultado bit a bit estable); fase 0 del detector = la muestra.
- **Resultado:** 4,6–6,4 % a 8x/48 kHz (×3,2 más rápido). `cpu_benchmark.csv`.

## Pendientes (abiertas)
- **I-5 Latencia en modo 1x:** 295 muestras aunque no haya sobremuestreo (el filtro y el guardián se mantienen para latencia constante). Alternativa: modo "Zero latency" sin guardián (TP no garantizado). Decisión del usuario.
- **I-6 Multibanda:** no implementado. El Core tiene `MultibandSplitter` (LR4 con compensación de fase, suma plana ±0,001 dB probada). Propuesta: 2–4 bandas con curva por banda; requiere medir IMD entre bandas.
- **I-7 ADAA de segundo orden / curva spline editable:** mejoraría la curva Hard a 2x. Pendiente de evaluación.
- **I-8 Comparación de caja negra con las referencias comerciales:** bloqueada por falta de licencias en el entorno de pruebas.
- **I-9 Prueba en DAW real** (FL Studio, Ableton Live 12, REAPER, Studio One, Cubase): pendiente del usuario en Windows.
