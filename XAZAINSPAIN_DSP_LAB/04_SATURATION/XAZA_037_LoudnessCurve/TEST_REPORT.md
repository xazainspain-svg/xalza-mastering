# TEST REPORT — XAZA Loudness Curve 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 6/6 OK, 9 aserciones
Criterio de alias: < −90 dBc con Input 0; empujado hacia el límite se informa.
Salida literal:
```
Randomness seeded to: 3525575187
latency 63 samples @48k; effect 0: bit-exact delayed copy
max |dA/dx - f| 6.09e-11; max |f(x)| for |x| <= 1: 1.000000000000; monotonic: yes
effect 0.25 curve 0.0, -60 dBFS: gain +1.0231 dB (pred +1.0231)
effect 0.25 curve 0.5, -60 dBFS: gain +1.3777 dB (pred +1.3776)
effect 0.25 curve 1.0, -60 dBFS: gain +1.7183 dB (pred +1.7183)
effect 0.50 curve 0.0, -60 dBFS: gain +1.9382 dB (pred +1.9382)
effect 0.50 curve 0.5, -60 dBFS: gain +2.5664 dB (pred +2.5664)
effect 0.50 curve 1.0, -60 dBFS: gain +3.1522 dB (pred +3.1522)
effect 1.00 curve 0.0, -60 dBFS: gain +3.5219 dB (pred +3.5218)
effect 1.00 curve 0.5, -60 dBFS: gain +4.5449 dB (pred +4.5449)
effect 1.00 curve 1.0, -60 dBFS: gain +5.4601 dB (pred +5.4600)
effect 100 % curve 100 %, 1 kHz -40.0 dBFS: fundamental gain +5.46 dB
effect 100 % curve 100 %, 1 kHz -24.0 dBFS: fundamental gain +5.44 dB
effect 100 % curve 100 %, 1 kHz -12.0 dBFS: fundamental gain +5.19 dB
effect 100 % curve 100 %, 1 kHz  -6.0 dBFS: fundamental gain +4.37 dB
effect 100 % curve 100 %, 1 kHz  -3.0 dBFS: fundamental gain +3.31 dB
effect 100 % curve 100 %, 1 kHz  +0.0 dBFS: fundamental gain +1.38 dB
input +6 dB, 2-tone 1.2 peak, clip on : output sample peak 1.000000 (+0.000 dBFS)
input +6 dB, 2-tone 1.2 peak, clip off: output sample peak 1.038490 (+0.328 dBFS)
15 kHz -3 dBFS, input +0 dB: largest alias below 20 kHz -138.6 dBc
15 kHz -3 dBFS, input +6 dB: largest alias below 20 kHz -117.3 dBc
15 kHz -3 dBFS, input +12 dB: largest alias below 20 kHz -100.8 dBc
blocks 512 / 1 / 37 / 256: identical
===============================================================================
All tests passed (9 assertions in 6 test cases)
```

## ASan + UBSan (Debug -O1)
Mismos 6 casos: `All tests passed (9 assertions in 6 test cases)`, sin errores del sanitizador.

## CPU (Benchmarks/lcv_bench, bloques de 256, estéreo)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
effect_full,44100,633.9,2.795
effect_full,48000,610.8,2.932
effect_full,96000,289.3,2.777
effect_full,192000,166.2,3.191
automated,44100,567.7,2.503
automated,48000,566.8,2.720
automated,96000,236.0,2.266
automated,192000,174.2,3.344
```

## pluginval (nivel 10, VST3, Linux, Xvfb)
4 ejecuciones seguidas: 4/4 `SUCCESS` (código de salida 0).
