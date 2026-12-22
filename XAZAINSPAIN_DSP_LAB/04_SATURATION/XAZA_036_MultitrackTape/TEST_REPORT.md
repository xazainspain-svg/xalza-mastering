# TEST REPORT — XAZA Multitrack Tape 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 7/7 OK, 9 aserciones
Criterio de alias: < −90 dBc hasta Input +12; con +18 se informa. La prueba de calibración es de coherencia (misma ganancia por dos caminos).
Salida literal:
```
Randomness seeded to: 1136602075
latency 63 samples @48k; mix 0: bit-exact delayed copy
7.5 ips NAB  (turnover 3183 Hz), -70 dBFS: max deviation 0.0053 dB (bump +2.26 dB, 16 kHz -6.15 dB)
7.5 ips CCIR (turnover 2274 Hz), -70 dBFS: max deviation 0.0053 dB (bump +2.26 dB, 16 kHz -6.15 dB)
 15 ips NAB  (turnover 3183 Hz), -70 dBFS: max deviation 0.0053 dB (bump +1.61 dB, 16 kHz -0.20 dB)
 15 ips CCIR (turnover 4547 Hz), -70 dBFS: max deviation 0.0053 dB (bump +1.61 dB, 16 kHz -0.20 dB)
 30 ips NAB  (turnover 9095 Hz), -70 dBFS: max deviation 0.0053 dB (bump +1.06 dB, 16 kHz -0.02 dB)
 30 ips CCIR (turnover 9095 Hz), -70 dBFS: max deviation 0.0053 dB (bump +1.06 dB, 16 kHz -0.02 dB)
calibration +0 dB: H3 -48.21 dBc (input +0 without calibration: -48.21)
calibration +3 dB: H3 -42.35 dBc (input +3 without calibration: -42.35)
calibration +6 dB: H3 -36.61 dBc (input +6 without calibration: -36.61)
calibration +9 dB: H3 -31.10 dBc (input +9 without calibration: -31.10)
input +6, -12 dBFS, 15 ips NAB: H3 at 300 Hz -34.1 dBc, at 5 kHz -25.8 dBc
input -12.0 dB, 1 kHz -12 dBFS: H2 -61.2 H3 -72.1 dBc
input  -6.0 dB, 1 kHz -12 dBFS: H2 -55.2 H3 -60.1 dBc
input  +0.0 dB, 1 kHz -12 dBFS: H2 -49.4 H3 -48.2 dBc
input  +6.0 dB, 1 kHz -12 dBFS: H2 -44.1 H3 -36.6 dBc
input +12.0 dB, 1 kHz -12 dBFS: H2 -40.3 H3 -26.0 dBc
input +18.0 dB, 1 kHz -12 dBFS: H2 -40.0 H3 -18.0 dBc
input +18 dB, 1 kHz -60 dBFS: H3 -108.1 dBc
15 kHz, input +6: largest alias below 20 kHz -128.2 dBc
15 kHz, input +12: largest alias below 20 kHz -102.8 dBc
15 kHz, input +18: largest alias below 20 kHz -74.8 dBc
blocks 512 / 1 / 37 / 256: identical
===============================================================================
All tests passed (9 assertions in 7 test cases)
```

## ASan + UBSan (Debug -O1)
Mismos 7 casos: `All tests passed (9 assertions in 7 test cases)`, sin errores del sanitizador.

## CPU (Benchmarks/mtt_bench, bloques de 256, estéreo)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
tape_15ips,44100,1256.9,5.543
tape_15ips,48000,1193.8,5.730
tape_15ips,96000,496.9,4.771
tape_15ips,192000,319.0,6.125
automated,44100,1088.4,4.799
automated,48000,1089.0,5.227
automated,96000,503.8,4.836
automated,192000,314.6,6.040
```

## pluginval (nivel 10, VST3, Linux, Xvfb)
4 ejecuciones seguidas: 4/4 `SUCCESS` (código de salida 0).
