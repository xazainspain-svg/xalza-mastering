# TEST REPORT — XAZA Air EQ 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 7/7 OK, 43 aserciones
Salida literal:
```
Randomness seeded to: 2351453300
neutral: bit-exact
    10 Hz -10.0 dB: designed  -10.0000 dB
    10 Hz  -4.0 dB: designed  -4.0000 dB
    10 Hz  +4.0 dB: designed  +4.0000 dB
    10 Hz +10.0 dB: designed  +10.0000 dB
    40 Hz -10.0 dB: processed -10.0000 dB
    40 Hz  -4.0 dB: processed -4.0000 dB
    40 Hz  +4.0 dB: processed +4.0000 dB
    40 Hz +10.0 dB: processed +10.0000 dB
   160 Hz -10.0 dB: processed -10.0000 dB
   160 Hz  -4.0 dB: processed -4.0000 dB
   160 Hz  +4.0 dB: processed +4.0000 dB
   160 Hz +10.0 dB: processed +10.0000 dB
   650 Hz -10.0 dB: processed -10.0000 dB
   650 Hz  -4.0 dB: processed -4.0000 dB
   650 Hz  +4.0 dB: processed +4.0000 dB
   650 Hz +10.0 dB: processed +10.0000 dB
  2500 Hz -10.0 dB: processed -10.0000 dB
  2500 Hz  -4.0 dB: processed -4.0000 dB
  2500 Hz  +4.0 dB: processed +4.0000 dB
  2500 Hz +10.0 dB: processed +10.0000 dB
rate  44100, Air  2500 Hz +10 dB: max |digital - analog| 1-20 kHz 0.070 dB; at 20 kHz 9.84 dB
rate  44100, Air  5000 Hz +10 dB: max |digital - analog| 1-20 kHz 0.188 dB; at 20 kHz 9.39 dB
rate  44100, Air 10000 Hz +10 dB: max |digital - analog| 1-20 kHz 0.350 dB; at 20 kHz 8.01 dB
rate  44100, Air 15000 Hz +10 dB: max |digital - analog| 1-20 kHz 0.389 dB; at 20 kHz 6.55 dB
rate  44100, Air 20000 Hz +10 dB: max |digital - analog| 1-20 kHz 0.371 dB; at 20 kHz 5.29 dB
rate  44100, Air 40000 Hz +10 dB: max |digital - analog| 1-20 kHz 0.214 dB; at 20 kHz 2.40 dB
rate  48000, Air  2500 Hz +10 dB: max |digital - analog| 1-20 kHz 0.061 dB; at 20 kHz 9.85 dB
rate  48000, Air  5000 Hz +10 dB: max |digital - analog| 1-20 kHz 0.169 dB; at 20 kHz 9.42 dB
rate  48000, Air 10000 Hz +10 dB: max |digital - analog| 1-20 kHz 0.333 dB; at 20 kHz 8.09 dB
rate  48000, Air 15000 Hz +10 dB: max |digital - analog| 1-20 kHz 0.389 dB; at 20 kHz 6.64 dB
rate  48000, Air 20000 Hz +10 dB: max |digital - analog| 1-20 kHz 0.382 dB; at 20 kHz 5.38 dB
rate  48000, Air 40000 Hz +10 dB: max |digital - analog| 1-20 kHz 0.222 dB; at 20 kHz 2.43 dB
rate  96000, Air  2500 Hz +10 dB: max |digital - analog| 1-20 kHz 0.018 dB; at 20 kHz 9.83 dB
rate  96000, Air  5000 Hz +10 dB: max |digital - analog| 1-20 kHz 0.060 dB; at 20 kHz 9.36 dB
rate  96000, Air 10000 Hz +10 dB: max |digital - analog| 1-20 kHz 0.127 dB; at 20 kHz 7.93 dB
rate  96000, Air 15000 Hz +10 dB: max |digital - analog| 1-20 kHz 0.122 dB; at 20 kHz 6.40 dB
rate  96000, Air 20000 Hz +10 dB: max |digital - analog| 1-20 kHz 0.084 dB; at 20 kHz 5.08 dB
rate  96000, Air 40000 Hz +10 dB: max |digital - analog| 1-20 kHz 0.138 dB; at 20 kHz 2.10 dB
Air +15 dB, all frequencies: never below 0 dB and rising: yes
processed vs design max |difference| 0.00000 dB
blocks 512 / 1 / 37 / 256: identical
Air +15 dB 40 kHz -> 2.5 kHz: largest envelope step per 1 ms 0.605 dB
===============================================================================
All tests passed (43 assertions in 7 test cases)
```
Criterios: neutro bit a bit; bandas ±0,01 dB en f; Air < 0,6 dB frente al analógico entre 1 y 20 kHz; Air ≥ 0 dB y creciente; curva procesada < 0,01 dB; bloques idénticos; paso de envolvente < 2 dB por ms.

## ASan + UBSan
Mismas pruebas con `-O1 -fsanitize=address,undefined`: 7/7, sin informes.

## Render (Benchmarks/air_render)
`results/air.csv`: Air +10 dB en las seis frecuencias (digital 48 kHz y analógico), Air 40 kHz a 44,1/96 kHz, estantería bilineal de referencia a 20 kHz, bandas ±6 dB; gráfica `Documentation/air.png`.

## CPU (Benchmarks/air_bench, results/bench.csv)
Estéreo, bloques de 256, las seis secciones activas.
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
all_sections,44100,24.8,0.110
all_sections,48000,27.5,0.132
all_sections,96000,37.5,0.360
all_sections,192000,32.9,0.632
automated,44100,47.4,0.209
automated,48000,47.4,0.228
automated,96000,51.5,0.494
automated,192000,47.3,0.907
```

## pluginval
`pluginval --strictness-level 10` sobre el VST3 Linux: 4 pasadas, 4 SUCCESS.

## Pendiente
Prueba en DAW (K-001). Windows/macOS: compilación en CI.
