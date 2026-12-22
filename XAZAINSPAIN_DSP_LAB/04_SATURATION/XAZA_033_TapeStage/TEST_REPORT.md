# TEST REPORT — XAZA Tape Stage 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 6/6 OK, 8 aserciones
Criterio de alias: < −90 dBc hasta Input +12; con +18 se informa.
Salida literal:
```
Randomness seeded to: 4137658506
latency 63 samples @48k; mix 0: bit-exact delayed copy
15 ips, bias under , -60 dBFS: max deviation from the predicted response 0.0051 dB (40 Hz +1.66, 16 kHz -0.06 dB)
15 ips, bias normal, -60 dBFS: max deviation from the predicted response 0.0052 dB (40 Hz +1.66, 16 kHz -1.02 dB)
15 ips, bias over  , -60 dBFS: max deviation from the predicted response 0.0052 dB (40 Hz +1.66, 16 kHz -2.46 dB)
30 ips, bias under , -60 dBFS: max deviation from the predicted response 0.0052 dB (40 Hz +0.28, 16 kHz +0.94 dB)
30 ips, bias normal, -60 dBFS: max deviation from the predicted response 0.0052 dB (40 Hz +0.28, 16 kHz -0.02 dB)
30 ips, bias over  , -60 dBFS: max deviation from the predicted response 0.0052 dB (40 Hz +0.28, 16 kHz -1.47 dB)
input +6, -12 dBFS, 15 ips: H3 at 300 Hz -34.3 dBc, at 5 kHz -25.9 dBc
input -12.0 dB, 1 kHz -12 dBFS: H2 -56.6 H3 -71.5 dBc
input  -6.0 dB, 1 kHz -12 dBFS: H2 -50.7 H3 -59.5 dBc
input  +0.0 dB, 1 kHz -12 dBFS: H2 -44.8 H3 -47.6 dBc
input  +6.0 dB, 1 kHz -12 dBFS: H2 -39.5 H3 -36.0 dBc
input +12.0 dB, 1 kHz -12 dBFS: H2 -35.7 H3 -25.4 dBc
input +18.0 dB, 1 kHz -12 dBFS: H2 -35.5 H3 -17.4 dBc
input +18 dB, 1 kHz -60 dBFS: H3 -107.6 dBc
15 kHz, input +6: largest alias below 20 kHz -133.1 dBc
15 kHz, input +12: largest alias below 20 kHz -119.4 dBc
15 kHz, input +18: largest alias below 20 kHz -83.5 dBc
blocks 512 / 1 / 37 / 256: identical
===============================================================================
All tests passed (8 assertions in 6 test cases)
```

## ASan + UBSan (Debug -O1)
Mismos 6 casos: `All tests passed (8 assertions in 6 test cases)`, sin errores del sanitizador.

## CPU (Benchmarks/tps_bench, bloques de 256, estéreo)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
tape_15ips,44100,1251.4,5.518
tape_15ips,48000,1177.6,5.652
tape_15ips,96000,512.5,4.920
tape_15ips,192000,318.6,6.116
automated,44100,1102.4,4.861
automated,48000,1106.4,5.311
automated,96000,491.1,4.714
automated,192000,305.5,5.866
```

## pluginval (nivel 10, VST3, Linux, Xvfb)
4 ejecuciones seguidas: 4/4 `SUCCESS` (código de salida 0).
