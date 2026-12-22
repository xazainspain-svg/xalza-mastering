# Test report — XAZA Band Maximizer 1.0.0

Linux x64, GCC, Release. Fecha 2026-12-22. Todo MEDIDO.

Criterios: latencia 168 @48k y |y − suma de bandas retardada| < 1e-6 bajo el techo; pico ≤ techo·(1+1e-6) con Spectral 0/50/100 %; bandas laterales con Spectral 100 % al menos 6 dB por debajo de Spectral 0; H3 con Adaptive 100 % al menos 3 dB por debajo de Adaptive 0; |y + delta − suma| < 1e-5; bloques 512/37 idénticos (< 1e-9).

## Tests (Catch2)
```
latency 168 samples @48k, max |y - delayed band sum| 2.98e-08
spectral 0.0 ceiling -0.3: peak -0.300000 dBFS
spectral 0.0 ceiling -1.0: peak -1.000000 dBFS
spectral 0.0 ceiling -6.0: peak -5.999999 dBFS
spectral 0.5 ceiling -0.3: peak -0.300000 dBFS
spectral 0.5 ceiling -1.0: peak -1.000000 dBFS
spectral 0.5 ceiling -6.0: peak -5.999999 dBFS
spectral 1.0 ceiling -0.3: peak -0.300000 dBFS
spectral 1.0 ceiling -1.0: peak -1.000000 dBFS
spectral 1.0 ceiling -6.0: peak -5.999999 dBFS
5 kHz sidebands (+-50/100 Hz) vs carrier: spectral 0 -23.9 dB, spectral 1 -33.1 dB
50 Hz H3: adaptive 0 -27.4 dBc, adaptive 1 -35.2 dBc (band release x4.00)
max |y + delta - band sum| 2.38e-07
block 512 vs 37: max diff 0
===============================================================================
All tests passed (15 assertions in 6 test cases)

```

## ASan + UBSan (Debug -O1)
All tests passed (15 assertions in 6 test cases). Sin errores de AddressSanitizer ni UBSan.

## Benchmark (Benchmarks/results/bench.csv)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
static,44100,334.3,1.474
static,48000,327.8,1.573
static,96000,326.8,3.137
static,192000,324.5,6.231
automated,44100,335.7,1.480
automated,48000,340.2,1.633
automated,96000,465.3,4.467
automated,192000,352.4,6.767
```

## pluginval
VST3, --strictness-level 10, 4 ejecuciones: 4/4 SUCCESS (EXIT 0).

## Pendiente
- Prueba en DAW Windows/macOS del usuario (NO VERIFICADO).
