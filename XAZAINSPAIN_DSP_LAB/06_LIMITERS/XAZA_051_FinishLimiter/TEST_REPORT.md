# Test report — XAZA Finish Limiter 1.0.0

Linux x64, GCC, Release. Fecha 2026-12-22. Todo MEDIDO.

Criterios: latencia 96 @48k y copia bit a bit; pico ≤ techo·(1+1e-6) con Enhance 100 % y 16 bit shaped; subida de Enhance ±0,05 dB de la fórmula; ruido TPDF 16 bit ±0,3 dB de D/2, en rejilla, shaping ≥ 6 dB menos ruido bajo ~2 kHz; Gain Match < 1e-6; delta < 1e-5; bloques 512/37 idénticos.

## Tests (Catch2)
```
latency 96 samples @48k, bit-exact delayed copy: yes
word length 0 ceiling -0.3: peak -0.300000 dBFS
word length 0 ceiling -6.0: peak -5.999999 dBFS
word length 16 ceiling -0.3: peak -0.300427 dBFS
word length 16 ceiling -6.0: peak -6.001007 dBFS
Enhance 100 %, 1 kHz -30 dBFS: lift +6.000 dB (expected +6.000)
Enhance 100 %, 1 kHz -10 dBFS: lift +3.523 dB (expected +3.505)
TPDF 16 bit: noise -96.35 dBFS RMS (theory -96.33), on grid yes; below ~2 kHz flat -110.29, shaped -120.92 dBFS
Gain Match max |y - x_d| 3.26e-09; max |y + delta - u_d| 1.79e-07; block 512 vs 37 max diff 0
===============================================================================
All tests passed (14 assertions in 5 test cases)

```

## ASan + UBSan (Debug -O1)
All tests passed (14 assertions in 5 test cases). Sin errores de AddressSanitizer ni UBSan.

## Benchmark (Benchmarks/results/bench.csv)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
static,44100,202.2,0.892
static,48000,170.0,0.816
static,96000,164.3,1.577
static,192000,189.7,3.641
automated,44100,169.4,0.747
automated,48000,157.9,0.758
automated,96000,158.1,1.518
automated,192000,158.5,3.043
```

## pluginval
VST3, --strictness-level 10, 4 ejecuciones: 4/4 SUCCESS (EXIT 0).

## Pendiente
- Prueba en DAW Windows/macOS del usuario (NO VERIFICADO).
