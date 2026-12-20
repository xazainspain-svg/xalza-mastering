# TEST_REPORT — XAZA PRECISION CLIP 1.0.0

Fecha: 2026-12-20 · Entorno: contenedor Linux x86-64 (Intel Xeon 2,3 GHz, 4 hilos), GCC 13.3 `-O3`, CMake 3.28, JUCE 9.0.7.
Todo lo que aparece aquí es **MEDIDO** y reproducible: pruebas `Tests/EngineTests.cpp`, mediciones `Benchmarks/measure.py`
(CSV/PNG en `Benchmarks/results/`), banco de CPU `Benchmarks/clip_bench.cpp`. Windows/macOS: compilación en CI, **sin prueba en DAW todavía**.

## 1. Resumen
| Comprobación | Resultado |
|---|---|
| Pruebas unitarias del motor (Catch2) | **9/9 grupos, 192 comprobaciones OK** |
| Pruebas de XazaDSP Core | **18/18 grupos, 14 676 comprobaciones OK** |
| pluginval 1.0.4, nivel 10, en proceso, con editor (Xvfb), 44,1/48/96 kHz × bloques 64–1024 | **SUCCESS** (VST3 Linux) |
| AddressSanitizer + UBSan (motor y Core) | ver §10 |
| True peak de salida, guardián activo, techo −1 dBFS, 6 señales × 3 drives | **peor caso −1,002 dBTP** |
| Latencia informada = latencia medida (impulso), 6 tasas × 5 factores | **30/30 exacta** |
| Salida idéntica bit a bit con bloques 16/37/128/512/2048 | **sí** |

## 2. Latencia (muestras, constante para todos los factores de sobremuestreo)
44,1 / 48 kHz: **295** (6,1 ms a 48 kHz) · 88,2 / 96 kHz: **255** · 176,4 / 192 kHz: igual fórmula (prueba `[latency]`).

## 3. Aliasing — `alias.csv`, `alias.png`
Hard, +12 dB de drive, tono −6 dBFS, techo −1 dBFS, 48 kHz. Potencia no armónica relativa al total (dB):

| Tono | 1x | 2x | 2x+ADAA | 4x | 4x+ADAA | 8x | 8x+ADAA | 16x | 16x+ADAA |
|---|---|---|---|---|---|---|---|---|---|
| 9 kHz | −11,9 | −32,6 | −46,5 | −46,4 | −67,2 | −60,2 | −83,5 | −67,1 | **−102,4** |
| 15 kHz | −11,9 | −23,3 | −42,4 | −48,5 | −64,9 | −51,4 | −84,0 | −61,4 | **−112,4** |

El ADAA aporta 14–51 dB adicionales según factor. (El tono de 3 kHz del CSV es conmensurable con 48 kHz: sus alias caen sobre armónicos y no se pueden separar; no se usa como métrica.)

## 4. Transparencia bajo el umbral — `transparency.csv`
Knee 25 %, techo 0 dBFS, drive 0, 8x. Residuo (salida − entrada retardada) relativo a la señal:

| Señal | Banda completa | Banda 20 Hz–20 kHz |
|---|---|---|
| music_like | −29,0 dB | **−85,5 dB** |
| pink_noise | −21,0 dB | **−71,7 dB** |
| sweep_exp (hasta 22,8 kHz) | −35,2 dB | −58,7 dB (borde del filtro de medida) |
| multitone 31,5 Hz–16 kHz | −76,4 dB | −76,4 dB |

La diferencia de banda completa es el límite intencionado de la ruta húmeda a 0,95·Nyquist (IMPROVEMENTS I-2). Prueba unitaria: tono de 1 kHz a −12 dBFS, nulo < −80 dB en 44,1/48/96/192 kHz, Hard y Knee, 1x/4x/16x.

## 5. Techo en true peak — `true_peak.csv`
Referencia de reconstrucción independiente: 16x, 4097 taps, Kaiser β 12 (comprobada con seno en fs/4 a 45°: error < 0,0001 dB).
Peor caso por señal (Hard, 16x, techo −1 dBFS, drive 6/12/18 dB): music_like −1,028 · pink −1,036 · white −1,002 · square −1,075 · bursts −1,094 · multitone −1,065 dBTP.
Prueba unitaria `[ceiling]`: 4 tasas × 5 curvas × 3 factores × 2 asimetrías = 120 casos ≤ techo + 0,05 dB con detector 16x/128 taps (peor: −1,0007 dBTP, 48 kHz 1x).
Sin guardián (I-1): +3,44 dBFS de pico de muestra con ruido blanco a +18 dB.

> Nota de método: el filtro por defecto de `scipy.signal.resample_poly` (β 5, 20 taps/fase) sobrestima los picos de transitorios hasta ~0,25 dB; por eso la referencia usa un filtro largo (ver comentario en measure.py).

## 6. THD (1 kHz, −6 dBFS, techo −1 dBFS, 16x) — `thd.csv`, `thd.png`
| Drive | Hard | Knee 25 % | Cubic | Tanh | Sigmoid |
|---|---|---|---|---|---|
| 0 dB | −137,9 | −137,9 | −38,3 | −32,2 | −29,4 |
| 6 dB | −26,8 | −26,1 | −25,3 | −21,9 | −20,3 |
| 12 dB | −11,8 | −12,0 | −12,9 | −14,2 | −14,1 |
| 18 dB | −8,7 | −8,8 | −9,1 | −10,0 | −10,5 |
H2 < −158 dBc en todas (curvas simétricas). Con asimetría 100 % (Tanh, +12 dB): H2 > −40 dBc y CC < −70 dBFS (prueba `[asymmetry]`).

## 7. IMD SMPTE (60 Hz + 7 kHz, 4:1, +6 dB de drive) — `imd_smpte.csv`
Hard −24,6 · Knee −19,1 · Cubic −16,2 · Tanh −12,3 · Sigmoid −10,5 dB. Las curvas suaves recortan antes (desde 0 dB), por eso modulan más con el mismo drive.

## 8. Comparación a sonoridad igualada (metodología inspirada en Slatin) — `loudness_matched_curves.csv`
Material sintético `music_like` (−6 dBFS de pico, sin audio de terceros). Cada curva se lleva por bisección al **mismo −9 LUFS integrado** con el **mismo techo −1 dBTP**, 16x, guardián activo; después se compara con la referencia lineal igualada en sonoridad:

| Curva | Drive necesario | LUFS | True peak | Cresta | Residuo vs lineal |
|---|---|---|---|---|---|
| Hard | 14,62 dB | −8,98 | −1,06 dBTP | 6,95 dB | −16,4 dB |
| Knee | 14,64 dB | −8,98 | −1,06 | 6,94 | −16,4 |
| Cubic | 15,15 dB | −8,99 | −1,06 | 6,91 | −16,1 |
| Tanh | 15,77 dB | −8,98 | −1,06 | 6,88 | −15,1 |
| Sigmoid | 16,34 dB | −8,99 | −1,06 | 6,87 | −14,2 |

Lectura: con este material, a igual sonoridad y techo, **Hard/Knee necesitan ~1,7 dB menos de drive y dejan 2,2 dB menos residuo** que Sigmoid. Esto es una medida objetiva de "cuánto cambia la señal", **no** una afirmación de que una curva suene mejor; la evaluación auditiva a ciegas queda pendiente (IMPROVEMENTS I-9).

## 9. CPU — `cpu_benchmark.csv` (Xeon 2,3 GHz, un hilo, estéreo, bloque 256)
| 48 kHz | 1x | 2x | 4x | 8x | 16x |
|---|---|---|---|---|---|
| Hard + ADAA | 2,3 % | 2,6 % | 3,2 % | 4,6 % | 7,4 % |
| Tanh + ADAA | 2,4 % | 3,0 % | 4,1 % | 6,4 % | 10,3 % |
(% de un núcleo en tiempo real; 96 kHz en el CSV.) Antes de la optimización I-4: 15 % a 8x.

## 10. Robustez
- NaN/Inf/1e30 en la entrada → salida finita (prueba `[robustness]`).
- Cambio brusco simultáneo de 6 parámetros: el mayor salto entre muestras durante la rampa ≤ 1,1 × el del estado estable (sin clics).
- Sin asignaciones ni bloqueos en `process()` (revisión de código; bloques mayores que el preparado se trocean).
- AddressSanitizer + UndefinedBehaviorSanitizer: resultado en la sección "Sanitizers" de PROJECT_STATUS.md del laboratorio.

## 11. Pendiente / no verificado
- Prueba en FL Studio, Ableton Live 12, REAPER, Studio One y Cubase (Windows 11): **no ejecutada** (no hay Windows en este entorno).
- pluginval en Windows/macOS: se ejecuta en CI (`.github/workflows/lab-precision-clip.yml`); resultado en el run.
- Equivalencia con StandardCLIP, ASH, Gold Clip, KClip 3, Saturate: **no validada** (sin licencias para caja negra).
- 176,4 kHz: cubierto en latencia; las demás pruebas usan 44,1/48/96/192 kHz.
