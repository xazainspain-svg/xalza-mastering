# Test report — XAZA Multiband Limiter 1.0.0

Linux x64, GCC, Release. Fecha 2026-12-22. Todo MEDIDO.

Criterios: latencia 192 @48k y desviación < 0,01 dB bajo los umbrales; pico ≤ techo·(1+1e-6) con ruido y seno a +18 dB; umbral grave −18: fundamental 40 Hz < −17 dBFS y 5 kHz ±0,05 dB; H3 decreciente con release 5/50/500 ms; link 0 % canal bajo ±0,01 dB, link 100 % < −25 dBFS; bloques 512/37 idénticos y |salida| ≤ 1 con parámetros moviéndose.

## Tests (Catch2)
```
[linear] latency 192 samples @48k; worst deviation from +6 dB, 20 Hz-18 kHz: 0.0000 dB
[ceiling] ceiling -0.3: noise +18 dB peak -0.300000 dBFS, 60 Hz sine +18 dB peak -0.300000 dBFS
[ceiling] ceiling -1.0: noise +18 dB peak -1.000000 dBFS, 60 Hz sine +18 dB peak -1.000000 dBFS
[ceiling] ceiling -6.0: noise +18 dB peak -5.999999 dBFS, 60 Hz sine +18 dB peak -5.999999 dBFS
[bands] low threshold -18: 40 Hz -17.36 dBFS (was -6.00), 5 kHz -20.000 dBFS (was -20.000)
[release] 50 Hz -6 dBFS +12 into -1: H3 at release 5 / 50 / 500 ms: -18.6 / -30.7 / -48.5 dBc
[link] quiet channel (-20 dBFS in, +6 dB input): link 100 % -26.00 dBFS, link 0 % -14.000 dBFS
All tests passed (70974 assertions in 6 test cases)
```

## ASan + UBSan (Debug -O1)
```
All tests passed (70974 assertions in 6 test cases)

```
Sin errores de AddressSanitizer ni UBSan.

## Benchmark (Benchmarks/results/bench.csv)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
four_bands,44100,236.9,1.045
four_bands,48000,222.9,1.070
four_bands,96000,212.1,2.036
four_bands,192000,275.4,5.288
automated,44100,371.1,1.636
automated,48000,390.5,1.874
automated,96000,385.1,3.697
automated,192000,331.4,6.364
```

## pluginval
VST3, --strictness-level 10, 4 ejecuciones: 4/4 SUCCESS (EXIT 0).

## Pendiente
- Prueba en DAW Windows/macOS del usuario (NO VERIFICADO).
