# TEST REPORT — XAZA Iron Stage 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 6/6 OK, 9 aserciones
Criterio de alias: < −90 dBc hasta Drive +12; con +18 se informa.
Salida literal:
```
Randomness seeded to: 129048785
latency 63 samples @48k; mix 0: bit-exact delayed copy
nickel, wide   , -60 dBFS: max deviation from the predicted response 0.0053 dB (10 kHz -0.00, 16 kHz -0.02 dB)
nickel, classic, -60 dBFS: max deviation from the predicted response 0.0053 dB (10 kHz +0.05, 16 kHz +0.23 dB)
nickel, vintage, -60 dBFS: max deviation from the predicted response 0.0053 dB (10 kHz +0.92, 16 kHz +0.83 dB)
steel , wide   , -60 dBFS: max deviation from the predicted response 0.0053 dB (10 kHz -0.00, 16 kHz -0.02 dB)
steel , classic, -60 dBFS: max deviation from the predicted response 0.0053 dB (10 kHz +0.05, 16 kHz +0.23 dB)
steel , vintage, -60 dBFS: max deviation from the predicted response 0.0053 dB (10 kHz +0.92, 16 kHz +0.83 dB)
drive +6, -12 dBFS, nickel: H3 at 50 Hz -19.8 dBc, at 2 kHz -34.1 dBc;  H2 at 50 Hz nickel -41.3, steel -29.4 dBc
input -12.0 dB, 1 kHz -12 dBFS: H2 -64.0 H3 -69.6 dBc
input  -6.0 dB, 1 kHz -12 dBFS: H2 -58.1 H3 -57.6 dBc
input  +0.0 dB, 1 kHz -12 dBFS: H2 -52.2 H3 -45.7 dBc
input  +6.0 dB, 1 kHz -12 dBFS: H2 -46.9 H3 -34.1 dBc
input +12.0 dB, 1 kHz -12 dBFS: H2 -43.1 H3 -23.5 dBc
input +18.0 dB, 1 kHz -12 dBFS: H2 -42.8 H3 -15.5 dBc
input +18 dB, 1 kHz -60 dBFS: H3 -105.6 dBc
15 kHz, input +6: largest alias below 20 kHz -137.5 dBc
15 kHz, input +12: largest alias below 20 kHz -132.5 dBc
15 kHz, input +18: largest alias below 20 kHz -103.8 dBc
blocks 512 / 1 / 37 / 256: identical
===============================================================================
All tests passed (9 assertions in 6 test cases)
```

## ASan + UBSan (Debug -O1)
Mismos 6 casos: `All tests passed (9 assertions in 6 test cases)`, sin errores del sanitizador.

## CPU (Benchmarks/irn_bench, bloques de 256, estéreo)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
steel_core,44100,1055.2,4.653
steel_core,48000,1076.6,5.168
steel_core,96000,479.4,4.602
steel_core,192000,291.5,5.596
automated,44100,1046.8,4.616
automated,48000,1052.5,5.052
automated,96000,468.0,4.493
automated,192000,299.1,5.743
```

## pluginval (nivel 10, VST3, Linux, Xvfb)
4 ejecuciones seguidas: 4/4 `SUCCESS` (código de salida 0).
