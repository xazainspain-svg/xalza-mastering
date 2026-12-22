# TEST REPORT — XAZA Parallel EQ 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 7/7 OK, 22 aserciones
Salida literal:
```
Randomness seeded to: 895916191
neutral: bit-exact
gain -18 dB: bell at f (processed) -18.0000 dB; low shelf at DC -18.0000 dB; high shelf at Nyquist -18.0000 dB
gain -6 dB: bell at f (processed) -6.0000 dB; low shelf at DC -6.0000 dB; high shelf at Nyquist -6.0000 dB
gain +3 dB: bell at f (processed) +3.0000 dB; low shelf at DC +3.0000 dB; high shelf at Nyquist +3.0000 dB
gain +12 dB: bell at f (processed) +12.0000 dB; low shelf at DC +12.0000 dB; high shelf at Nyquist +12.0000 dB
two +6 dB bells (800 Hz, 1.6 kHz): parallel 7.322 dB / series 9.490 dB at 1131 Hz; parallel 7.402 dB at 800 Hz
4 bands + filters: processed vs design max |difference| 0.00000 dB
40 random settings: 40 finite, largest impulse-response level after 1.875 s -240.0 dBFS
HP 40 Hz: -3.010 dB at f, slope 5-10 Hz 12.03 dB/oct; LP 15 kHz: -3.010 dB at f
blocks 512 / 1 / 37 / 256: identical
+18 dB bell switched on: largest envelope step per 1 ms cycle 0.792 dB
===============================================================================
All tests passed (22 assertions in 7 test cases)
```
Criterios: neutro bit a bit; campana sola ±0,01 dB en f (procesada); estanterías ±0,001 dB en DC / Nyquist; interacción > 0,5 dB frente a serie; curva procesada < 0,01 dB; 40 ajustes aleatorios finitos y con cola < −120 dBFS; filtros −3,01 ± 0,01 dB y 12 ± 0,3 dB/oct; bloques idénticos; paso de envolvente < 2 dB por ms.

## ASan + UBSan
Mismas pruebas con `-O1 -fsanitize=address,undefined`: 7/7, sin informes.

## Render (Benchmarks/prl_render)
`results/parallel.csv`: dos campanas en paralelo frente a serie y estantería grave +6 dB con Q 0,5 / 0,7 / 1,2 / 2; gráfica `Documentation/parallel.png`. Valle tras el codo: −0,96 / −1,54 / −3,03 / −5,30 dB; joroba máxima +5,91 / +5,98 / +6,47 / +8,44 dB.

## CPU (Benchmarks/prl_bench, results/bench.csv)
Estéreo, bloques de 256.
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
bands,44100,25.4,0.112
bands,48000,23.2,0.111
bands,96000,23.2,0.222
bands,192000,23.2,0.445
bands_filters,44100,31.6,0.139
bands_filters,48000,31.1,0.149
bands_filters,96000,31.3,0.301
bands_filters,192000,31.6,0.607
automated,44100,38.8,0.171
automated,48000,38.1,0.183
automated,96000,38.2,0.366
automated,192000,38.8,0.745
```

## pluginval
`pluginval --strictness-level 10` sobre el VST3 Linux: 4 pasadas, 4 SUCCESS.

## Pendiente
Prueba en DAW (K-001). Windows/macOS: compilación en CI.
