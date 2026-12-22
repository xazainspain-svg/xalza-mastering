# Test report — XAZA Mode Limiter 1.0.0

Linux x64, GCC, Release. Fecha 2026-12-22. Todo MEDIDO.

Criterios: latencia 256 @48k y copia bit a bit; pico de muestra ≤ techo·(1+1e-6) en 4 modos × ISP; fs/4 a 45°: true peak sin ISP > techo + 2,5 dB y con ISP < techo + 0,1 dB; H3 Classic < Modern < Aggressive; Soft = ley ±0,02 dB y Modern intacto ±0,01; delta < 1e-5; bloques 512/37 idénticos.

## Tests (Catch2)
```
latency 256 samples @48k, bit-exact delayed copy: yes
mode 0 isp 0: peak -0.300000 dBFS
mode 0 isp 1: peak -0.300000 dBFS
mode 1 isp 0: peak -0.300000 dBFS
mode 1 isp 1: peak -0.300000 dBFS
mode 2 isp 0: peak -0.300000 dBFS
mode 2 isp 1: peak -0.300000 dBFS
mode 3 isp 0: peak -0.300004 dBFS
mode 3 isp 1: peak -0.300004 dBFS
fs/4 sine, ceiling -1 dBFS: true peak (8x) ISP off 2.10 dBTP, on -0.91 dBTP
50 Hz H3: Modern -33.8, Classic -44.9, Aggressive -27.2 dBc; 1 kHz -3 dBFS under a 0 dBFS ceiling: Modern -3.000, Soft -3.139 dBFS
Soft expected from the gain law: -3.139 dBFS
max |y + delta - u_d| 1.79e-07; block 512 vs 37 max diff 0
===============================================================================
All tests passed (19 assertions in 5 test cases)

```

## ASan + UBSan (Debug -O1)
All tests passed (19 assertions in 5 test cases). Sin errores de AddressSanitizer ni UBSan.

## Benchmark (Benchmarks/results/bench.csv)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
static,44100,447.5,1.973
static,48000,394.0,1.891
static,96000,431.6,4.143
static,192000,275.2,5.283
automated,44100,477.4,2.105
automated,48000,423.8,2.034
automated,96000,420.4,4.035
automated,192000,424.8,8.155
```

## pluginval
VST3, --strictness-level 10, 4 ejecuciones: 4/4 SUCCESS (EXIT 0).

## Pendiente
- Prueba en DAW Windows/macOS del usuario (NO VERIFICADO).
