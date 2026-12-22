# TEST REPORT — XAZA Twin Drive 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 7/7 OK, 12 aserciones
Criterios: fórmula ≤ 0,01 dB solo por encima de −100 dBc (debajo limita la resolución float de la salida; se imprime); alias < −90 dBc hasta +12/+12, con +24/+24 se informa.
Salida literal:
```
Randomness seeded to: 360218140
latency 63 samples @48k; amounts 0: bit-exact delayed copy
even +12 dB, -6 dBFS: H2 -10.4 dBc, largest odd (H3/H5) -157.3 dBc
odd  +12 dB, -6 dBFS: H3 -15.5 dBc, largest even (H2/H4) -217.7 dBc
drive  0.0 mix 0.5, -40 dBFS: even H2 -58.062 (pred -58.062)  odd H3 -107.630 (pred -107.605)
drive  0.0 mix 1.0, -40 dBFS: even H2 -52.041 (pred -52.041)  odd H3 -101.586 (pred -101.584)
drive 12.0 mix 0.5, -40 dBFS: even H2 -46.065 (pred -46.065)  odd H3 -83.609 (pred -83.609)
drive 12.0 mix 1.0, -40 dBFS: even H2 -40.044 (pred -40.045)  odd H3 -77.586 (pred -77.587)
drive 24.0 mix 0.5, -40 dBFS: even H2 -34.115 (pred -34.117)  odd H3 -59.684 (pred -59.687)
drive 24.0 mix 1.0, -40 dBFS: even H2 -28.095 (pred -28.096)  odd H3 -53.637 (pred -53.639)
6 kHz tone H2: Full -13.7, Low focus -76.1 dBc;  150 Hz tone H2: Full -13.7, High focus -102.2 dBc
even +24 dB, 1 kHz -6 dBFS: DC over the 2nd second -176.6 dBFS
15 kHz, drives +6/+6: largest alias below 20 kHz -126.8 dBc
15 kHz, drives +12/+12: largest alias below 20 kHz -119.8 dBc
15 kHz, drives +24/+24: largest alias below 20 kHz -76.8 dBc
blocks 512 / 1 / 37 / 256: identical
===============================================================================
All tests passed (12 assertions in 7 test cases)
```

## ASan + UBSan (Debug -O1)
Mismos 7 casos: `All tests passed (12 assertions in 7 test cases)`, sin errores del sanitizador.

## CPU (Benchmarks/twd_bench, bloques de 256, estéreo)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
both_generators,44100,2563.6,11.304
both_generators,48000,2553.3,12.256
both_generators,96000,1168.0,11.213
both_generators,192000,745.0,14.304
automated,44100,2576.7,11.362
automated,48000,2585.7,12.411
automated,96000,790.0,7.584
automated,192000,504.5,9.687
```

## pluginval (nivel 10, VST3, Linux, Xvfb)
4 ejecuciones seguidas: 4/4 `SUCCESS` (código de salida 0).
