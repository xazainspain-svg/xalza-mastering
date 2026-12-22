# Test report — XAZA Stage Limiter 1.0.0

Linux x64, GCC, Release. Fecha 2026-12-22. Todo MEDIDO.

Criterios: latencia 216 @48k y copia retardada bit a bit bajo el techo; pico ≤ techo·(1+1e-6) con headroom 0/2/6 dB; H3 decreciente al bajar el headroom (6 → 2 → 0); Auto 100 % < Auto 0 %; |y + delta − u_d| < 1e-6; link 0 % ±0,01 dB y 100 % < −25 dBFS; LUFS corto plazo ±0,1 del teórico; bloques 512/37 idénticos y |salida| ≤ 1 con parámetros moviéndose.

## Tests (Catch2)
```
[linear] latency 216 samples @48k; -1 dBFS sine under a 0 dBFS ceiling: output = input delayed, bit for bit
[ceiling] headroom 0 dB, ceiling -0.3: noise +18 peak -0.300000, 60 Hz +18 peak -0.300000 dBFS
[ceiling] headroom 0 dB, ceiling -6.0: noise +18 peak -5.999999, 60 Hz +18 peak -6.000000 dBFS
[ceiling] headroom 2 dB, ceiling -0.3: noise +18 peak -0.300000, 60 Hz +18 peak -0.300000 dBFS
[ceiling] headroom 2 dB, ceiling -6.0: noise +18 peak -5.999999, 60 Hz +18 peak -6.000000 dBFS
[ceiling] headroom 6 dB, ceiling -0.3: noise +18 peak -0.300000, 60 Hz +18 peak -0.300000 dBFS
[ceiling] headroom 6 dB, ceiling -6.0: noise +18 peak -5.999999, 60 Hz +18 peak -5.999999 dBFS
[stages] 50 Hz -6 dBFS +12 into -1 (fast 20 ms, slow 400 ms): H3 headroom 6 / 2 / 0 dB: -24.9 / -33.3 / -48.7 dBc
[auto] H3 auto release 0 / 100 %: -33.3 / -39.4 dBc
[misc] |y + delta - u_d| 1.18e-07; quiet channel link 0 / 100 %: -14.000 / -26.00 dBFS; 1 kHz -20 dBFS stereo short-term -19.99 LUFS (expected -20.00: BS.1770 1 kHz sine per channel = dBFS - 3.01, two channels + 3.01)
All tests passed (118764 assertions in 6 test cases)
```

## ASan + UBSan (Debug -O1)
```
All tests passed (118764 assertions in 6 test cases)

```
Sin errores de AddressSanitizer ni UBSan.

## Benchmark (Benchmarks/results/bench.csv)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
two_stages,44100,147.1,0.649
two_stages,48000,146.1,0.701
two_stages,96000,144.4,1.386
two_stages,192000,151.6,2.910
automated,44100,150.3,0.663
automated,48000,152.7,0.733
automated,96000,153.0,1.469
automated,192000,154.1,2.959
```

## pluginval
VST3, --strictness-level 10, 4 ejecuciones: 4/4 SUCCESS (EXIT 0). Una tanda anterior dio 4 cortes en la prueba Editor porque el servidor X virtual (Xvfb) se había caído; el 046, ya validado, fallaba igual. Con Xvfb reiniciado, 4/4.

## Pendiente
- Prueba en DAW Windows/macOS del usuario (NO VERIFICADO).
