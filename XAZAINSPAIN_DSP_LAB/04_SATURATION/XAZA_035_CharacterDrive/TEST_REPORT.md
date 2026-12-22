# TEST REPORT — XAZA Character Drive 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 7/7 OK, 17 aserciones
Criterio de alias: < −80 dBc con drive +12; con +24/+36 se informa.
Salida literal:
```
Randomness seeded to: 3777348787
latency 63 samples @48k; mix 0: bit-exact delayed copy
max |dA/du - f| over -4..4, all styles: 8.95e-11
soft  drive +24, -70 dBFS: max deviation from the predicted response 0.0042 dB
hard  drive +24, -70 dBFS: max deviation from the predicted response 0.0042 dB
asym  drive +24, -70 dBFS: max deviation from the predicted response 0.0042 dB
diode drive +24, -70 dBFS: max deviation from the predicted response 0.0042 dB
soft  drive +12, 1 kHz -12 dBFS: H2 -217.3 H3 -23.5 dBc
hard  drive +12, 1 kHz -12 dBFS: H2 -217.5 H3 -19.1 dBc
asym  drive +12, 1 kHz -12 dBFS: H2 -17.3 H3 -26.6 dBc
diode drive +12, 1 kHz -12 dBFS: H2 -26.4 H3 -27.6 dBc
soft  1 kHz -18 dBFS, THD (H2..H7) for drive 0/12/24/36: -57.6 -34.1 -15.2 -8.5 dB
hard  1 kHz -18 dBFS, THD (H2..H7) for drive 0/12/24/36: -57.5 -33.0 -10.8 -7.9 dB
asym  1 kHz -18 dBFS, THD (H2..H7) for drive 0/12/24/36: -32.5 -21.1 -13.5 -8.5 dB
diode 1 kHz -18 dBFS, THD (H2..H7) for drive 0/12/24/36: -57.7 -34.3 -16.3 -9.3 dB
soft  15 kHz, drive +12: largest alias below 20 kHz -138.8 dBc
soft  15 kHz, drive +24: largest alias below 20 kHz -87.5 dBc
soft  15 kHz, drive +36: largest alias below 20 kHz -64.0 dBc
hard  15 kHz, drive +12: largest alias below 20 kHz -120.0 dBc
hard  15 kHz, drive +24: largest alias below 20 kHz -74.3 dBc
hard  15 kHz, drive +36: largest alias below 20 kHz -62.0 dBc
asym  15 kHz, drive +12: largest alias below 20 kHz -134.7 dBc
asym  15 kHz, drive +24: largest alias below 20 kHz -85.4 dBc
asym  15 kHz, drive +36: largest alias below 20 kHz -64.5 dBc
diode 15 kHz, drive +12: largest alias below 20 kHz -130.4 dBc
diode 15 kHz, drive +24: largest alias below 20 kHz -96.8 dBc
diode 15 kHz, drive +36: largest alias below 20 kHz -67.6 dBc
blocks 512 / 1 / 37 / 256: identical
===============================================================================
All tests passed (17 assertions in 7 test cases)
```

## ASan + UBSan (Debug -O1)
Mismos 7 casos: `All tests passed (17 assertions in 7 test cases)`, sin errores del sanitizador.

## CPU (Benchmarks/chd_bench, bloques de 256, estéreo)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
diode_filters,44100,1715.6,7.565
diode_filters,48000,1713.3,8.224
diode_filters,96000,787.1,7.556
diode_filters,192000,497.8,9.558
automated,44100,1727.4,7.617
automated,48000,1736.7,8.336
automated,96000,796.5,7.646
automated,192000,498.6,9.573
```

## pluginval (nivel 10, VST3, Linux, Xvfb)
4 ejecuciones seguidas: 4/4 `SUCCESS` (código de salida 0).
