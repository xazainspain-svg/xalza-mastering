# Test report — XAZA Target Maximizer 1.0.0

Linux x64, GCC, Release. Fecha 2026-12-22. Todo MEDIDO.

Criterios: latencia 240 @48k y copia retardada bit a bit bajo el techo; pico ≤ techo·(1+1e-6) en los 3 estilos; H3 Smooth < Clean < Punch; Auto Gain: |ST − objetivo| < 0,5 LU tras 40 s y ajuste sin cambios con Auto apagado; |y + delta − u_d| < 1e-5; bloques 512/37 idénticos (< 1e-9).

## Tests (Catch2)
```
latency 240 samples @48k, bit-exact delayed copy: yes
style 0 ceiling -0.3: peak -0.300000 dBFS
style 0 ceiling -6.0: peak -6.000000 dBFS
style 1 ceiling -0.3: peak -0.300000 dBFS
style 1 ceiling -6.0: peak -6.000000 dBFS
style 2 ceiling -0.3: peak -0.300000 dBFS
style 2 ceiling -6.0: peak -6.000000 dBFS
50 Hz H3 (+12 into -1, release 100 ms): Punch -32.3, Clean -35.0, Smooth -44.9 dBc
target -12 LUFS: short-term after 40 s -12.00 LUFS, offset +12.62 dB; offset 5 s after Auto off +12.62 dB
max |y + delta - delayed input| 1.79e-07
block 512 vs 37: max diff 0
===============================================================================
All tests passed (14 assertions in 6 test cases)

```

## ASan + UBSan (Debug -O1)
All tests passed (14 assertions in 6 test cases). Sin errores de AddressSanitizer ni UBSan.

## Benchmark (Benchmarks/results/bench.csv)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
static,44100,117.7,0.519
static,48000,117.5,0.564
static,96000,118.2,1.134
static,192000,118.6,2.278
automated,44100,132.5,0.584
automated,48000,126.8,0.609
automated,96000,128.8,1.236
automated,192000,124.7,2.394
```

## pluginval
VST3, --strictness-level 10, 4 ejecuciones: 4/4 SUCCESS (EXIT 0).

## Pendiente
- Prueba en DAW Windows/macOS del usuario (NO VERIFICADO).
