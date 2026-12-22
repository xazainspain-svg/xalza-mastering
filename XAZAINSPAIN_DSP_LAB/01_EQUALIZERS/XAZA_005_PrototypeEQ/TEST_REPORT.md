# TEST REPORT — XAZA Prototype EQ 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 7/7 OK, 94 aserciones
Salida literal:
```
Randomness seeded to: 203038139
neutral: bit-exact
order 1: Butterworth HP -3.005 LP -3.015 dB at fc, slope 5.97 dB/oct | Bessel HP -3.005 LP -3.015 | Chebyshev LP passband -0.503..-0.000, at fc -0.505
order 2: Butterworth HP -3.010 LP -3.010 dB at fc, slope 12.04 dB/oct | Bessel HP -3.010 LP -3.010 | Chebyshev LP passband -0.500..0.000, at fc -0.500
order 3: Butterworth HP -3.005 LP -3.015 dB at fc, slope 18.06 dB/oct | Bessel HP -3.008 LP -3.015 | Chebyshev LP passband -0.501..-0.000, at fc -0.505
order 4: Butterworth HP -3.010 LP -3.010 dB at fc, slope 24.08 dB/oct | Bessel HP -3.010 LP -3.010 | Chebyshev LP passband -0.500..0.000, at fc -0.500
order 5: Butterworth HP -3.005 LP -3.015 dB at fc, slope 30.10 dB/oct | Bessel HP -3.008 LP -3.015 | Chebyshev LP passband -0.503..-0.001, at fc -0.505
order 6: Butterworth HP -3.010 LP -3.010 dB at fc, slope 36.12 dB/oct | Bessel HP -3.010 LP -3.010 | Chebyshev LP passband -0.500..0.000, at fc -0.500
order 7: Butterworth HP -3.005 LP -3.015 dB at fc, slope 42.14 dB/oct | Bessel HP -3.009 LP -3.015 | Chebyshev LP passband -0.504..-0.001, at fc -0.505
order 8: Butterworth HP -3.010 LP -3.010 dB at fc, slope 48.16 dB/oct | Bessel HP -3.010 LP -3.010 | Chebyshev LP passband -0.500..0.000, at fc -0.500
Linkwitz-Riley 2: at fc -6.021 dB, |LP - HP| max deviation 20 Hz-5 kHz 0.0000 dB (at 113 Hz), 20 Hz-16 kHz 0.0000 dB
Linkwitz-Riley 4: at fc -6.021 dB, |LP + HP| max deviation 20 Hz-5 kHz 0.0000 dB (at 64 Hz), 20 Hz-16 kHz 0.0000 dB
Linkwitz-Riley 6: at fc -6.021 dB, |LP - HP| max deviation 20 Hz-5 kHz 0.0000 dB (at 33 Hz), 20 Hz-16 kHz 0.0000 dB
Linkwitz-Riley 8: at fc -6.021 dB, |LP + HP| max deviation 20 Hz-5 kHz 0.0000 dB (at 32 Hz), 20 Hz-16 kHz 0.0000 dB
order 4, LP 2 kHz: group delay change 50 Hz -> 1.5 kHz: Bessel 0.31 %, Butterworth 46.71 %
order 8, LP 2 kHz: group delay change 50 Hz -> 1.5 kHz: Bessel 0.01 %, Butterworth 41.50 %
processed vs design, 8 bands: max |difference| 0.00000 dB
notch at f -240.0 dB; all-pass max |dB| 0.00000; 1st-order low shelf +6: 12 Hz 5.977, f 3.000, 15 kHz 0.001 dB
Left band -12 dB: left-only input -> L -12.000 dB, R -240.0 dBFS; mid input -> L -12.000, R 0.000 dB
Right band -12 dB: left-only input -> L 0.000 dB, R -240.0 dBFS; mid input -> L 0.000, R -12.000 dB
Mid band -12 dB: left-only input -> L -4.074 dB, R -28.5 dBFS; mid input -> L -12.000, R -12.000 dB
Side band -12 dB: left-only input -> L -4.074 dB, R -28.5 dBFS; mid input -> L 0.000, R 0.000 dB
blocks 512 / 1 / 37 / 256: identical
===============================================================================
All tests passed (94 assertions in 7 test cases)
```
Criterios: neutro bit a bit; Butterworth y Bessel −3,01 ± 0,02 dB en f; pendiente 6,02·n ± 0,1·n dB/oct; Chebyshev máx. < 0,01 dB, mín. > −0,52 dB, −0,5 ± 0,03 dB en f; Linkwitz-Riley −6,02 ± 0,03 dB en f y |LP ± HP| < 0,001 dB (20 Hz … 16 kHz); variación del retardo de grupo de Bessel < ¼ de la de Butterworth; curva procesada < 0,01 dB; notch < −60 dB, all-pass < 0,001 dB, estantería 1.er orden +3 ± 0,05 dB en f; rutas ±0,01 dB; bloques idénticos.

## ASan + UBSan
Mismas pruebas con `-O1 -fsanitize=address,undefined`: 7/7, sin informes.

## Render (Benchmarks/pte_render)
`results/prototypes.csv`: magnitud y retardo de grupo de los cuatro prototipos (paso bajo 48 dB/oct a 1 kHz, 48 kHz); gráfica `Documentation/prototypes.png`.

## CPU (Benchmarks/pte_bench, results/bench.csv)
Estéreo, bloques de 256, 8 bandas activas. typical: cortes 12/24 dB/oct; steep48: todo de orden 8; steep48_routed: además rutas Left/Mid/Side/Right.
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
typical,44100,85.9,0.379
typical,48000,82.0,0.394
typical,96000,84.3,0.809
typical,192000,84.7,1.626
steep48,44100,109.2,0.481
steep48,48000,93.8,0.450
steep48,96000,53.5,0.513
steep48,192000,52.6,1.011
steep48_routed,44100,51.4,0.227
steep48_routed,48000,55.4,0.266
steep48_routed,96000,52.2,0.501
steep48_routed,192000,59.7,1.145
```

## pluginval
`pluginval --strictness-level 10` sobre el VST3 Linux: 4 pasadas, 4 SUCCESS.

## Pendiente
Prueba en DAW (K-001). Windows/macOS: compilación en CI.
