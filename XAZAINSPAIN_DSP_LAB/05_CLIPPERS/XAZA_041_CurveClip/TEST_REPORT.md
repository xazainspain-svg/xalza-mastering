# TEST REPORT — XAZA Curve Clip 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 7/7 OK
Criterios: |A' − f| < 1e-6 y |s| ≤ 1; misma latencia en 4x/8x/16x y desviación bajo el techo < 0,01 dB; |y − g·x_d − delta| < 1e-5 y Delta Hard bajo el techo < −90 dBFS; Gain Match ±0,01 dB; pico < techo + 2 dB (se informa por curva); alias 16x < 8x < 4x y 8x < −80 dBc; bloques 512/37 idénticos y cambio de calidad sin valores no finitos.
Salida literal:
```
Randomness seeded to: 247799781
[curves] worst |A' - f| = 6.08e-10
[linear] latency 4x/8x/16x: 63 63 63 samples @48k; worst deviation from +6 dB: 0.0074 dB
[delta] |y - g x_d - delta| max 2.62e-08; Hard below ceiling: delta peak -113.6 dBFS
[match] hard input +12, -40 dBFS sine -> -40.0000 dBFS
[match] tanh input +12, -40 dBFS sine -> -40.0034 dBFS
[ceiling] hard  1 kHz 0 dBFS +18 into -6 dBFS: sample peak -5.136 dBFS, H3 -9.6 dBc
[ceiling] cubic 1 kHz 0 dBFS +18 into -6 dBFS: sample peak -5.320 dBFS, H3 -9.6 dBc
[ceiling] tanh  1 kHz 0 dBFS +18 into -6 dBFS: sample peak -5.780 dBFS, H3 -9.7 dBc
[ceiling] alg   1 kHz 0 dBFS +18 into -6 dBFS: sample peak -5.928 dBFS, H3 -9.8 dBc
[alias] Hard +12, worst alias below 20 kHz: 4x -75.5, 8x -81.6, 16x -118.3 dBc
===============================================================================
All tests passed (64275 assertions in 7 test cases)

```

## ASan + UBSan (Debug -O1)
Mismos 7 casos: `All tests passed (64275 assertions in 7 test cases)`, sin errores del sanitizador.

## CPU (Benchmarks/cvc_bench, bloques de 256, estéreo, Tanh)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
q4x,44100,554.2,2.444
q4x,48000,556.8,2.673
q4x,96000,271.0,2.601
q4x,192000,284.8,5.468
q8x,44100,1022.2,4.508
q8x,48000,1012.6,4.860
q8x,96000,443.4,4.257
q8x,192000,283.5,5.443
q16x,44100,2061.5,9.090
q16x,48000,2116.1,10.158
q16x,96000,894.1,8.583
q16x,192000,539.5,10.359
automated,44100,1041.9,4.594
automated,48000,1046.0,5.021
automated,96000,456.9,4.386
automated,192000,289.1,5.550
```

## pluginval (nivel 10, VST3, Linux, Xvfb)
4 ejecuciones en paralelo: 4/4 `SUCCESS` (código 0).
