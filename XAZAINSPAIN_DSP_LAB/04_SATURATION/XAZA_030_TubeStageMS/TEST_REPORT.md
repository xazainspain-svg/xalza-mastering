# TEST REPORT — XAZA Tube Stage MS 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 7/7 OK, 12 aserciones
Criterio de alias: < −90 dBc hasta drives +12/+12; con +24/+24 se informa sin criterio (−48,5 dBc).
Salida literal:
```
Randomness seeded to: 392610729
latency 63 samples @48k; mix 0: bit-exact delayed copy
triode  0.0 pentode  0.0, -60 dBFS: gain +0.0001 dB, H2 -71.4 dBc
triode  0.0 pentode 12.0, -60 dBFS: gain +0.0000 dB, H2 -71.4 dBc
triode  0.0 pentode 24.0, -60 dBFS: gain -0.0005 dB, H2 -71.4 dBc
triode 12.0 pentode  0.0, -60 dBFS: gain +0.0001 dB, H2 -59.4 dBc
triode 12.0 pentode 12.0, -60 dBFS: gain +0.0000 dB, H2 -59.4 dBc
triode 12.0 pentode 24.0, -60 dBFS: gain -0.0005 dB, H2 -59.4 dBc
triode 24.0 pentode  0.0, -60 dBFS: gain -0.0000 dB, H2 -47.4 dBc
triode 24.0 pentode 12.0, -60 dBFS: gain -0.0000 dB, H2 -47.4 dBc
triode 24.0 pentode 24.0, -60 dBFS: gain -0.0006 dB, H2 -47.4 dBc
triode 12 dB bias 0:   H2 -217.8 H3 -15.3 dBc
triode 12 dB bias 0.5: H2 -19.8 H3 -15.9 dBc
pentode 12 dB:         H2 -217.7 H3 -15.4 dBc
drives  0.0 dB, -12 dBFS: THD -32.8 dB
drives  6.0 dB, -12 dBFS: THD -26.1 dB
drives 12.0 dB, -12 dBFS: THD -18.9 dB
drives 18.0 dB, -12 dBFS: THD -13.0 dB
drives 24.0 dB, -12 dBFS: THD -9.6 dB
15 kHz, drives +6/+6: largest alias below 20 kHz -137.4 dBc
15 kHz, drives +12/+12: largest alias below 20 kHz -94.6 dBc
15 kHz, drives +24/+24: largest alias below 20 kHz -48.5 dBc
M/S, side mix 0: pure side max |error| 1.42e-08; mono (mid) H3 -11.2 dBc
blocks 512 / 1 / 37 / 256: identical
===============================================================================
All tests passed (12 assertions in 7 test cases)
```

## ASan + UBSan (Debug -O1)
Mismos 7 casos: `All tests passed (12 assertions in 7 test cases)`, sin errores del sanitizador.

## CPU (Benchmarks/tvm_bench, bloques de 256, estéreo)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
both_stages_ms,44100,1897.4,8.367
both_stages_ms,48000,1887.1,9.058
both_stages_ms,96000,913.6,8.771
both_stages_ms,192000,533.1,10.235
automated,44100,1987.3,8.763
automated,48000,1976.3,9.486
automated,96000,907.6,8.713
automated,192000,553.2,10.621
```

## pluginval (nivel 10, VST3, Linux, Xvfb)
4 ejecuciones seguidas: 4/4 `SUCCESS` (código de salida 0).
