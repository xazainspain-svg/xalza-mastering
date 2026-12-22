# TEST REPORT — XAZA Program EQ 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 7/7 OK, 28 aserciones
Salida literal:
```
Randomness seeded to: 800078793
neutral: bit-exact
knob 2: low boost at DC +2.7000 dB (want +2.70); low atten at DC -3.5000 dB (want -3.50); high boost at 8 kHz (processed) +3.2000 dB (want +3.20)
knob 5: low boost at DC +6.7500 dB (want +6.75); low atten at DC -8.7500 dB (want -8.75); high boost at 8 kHz (processed) +8.0000 dB (want +8.00)
knob 10: low boost at DC +13.5000 dB (want +13.50); low atten at DC -17.5000 dB (want -17.50); high boost at 8 kHz (processed) +16.0000 dB (want +16.00)
 20 Hz, boost 5 + atten 5: bump +0.89 dB at 13.3 Hz, dip -2.89 dB at 30.1 Hz
 30 Hz, boost 5 + atten 5: bump +0.89 dB at 19.9 Hz, dip -2.89 dB at 45.1 Hz
 60 Hz, boost 5 + atten 5: bump +0.89 dB at 39.8 Hz, dip -2.89 dB at 90.2 Hz
100 Hz, boost 5 + atten 5: bump +0.89 dB at 66.6 Hz, dip -2.89 dB at 150.0 Hz
high boost 9.6 dB at 10 kHz: half-gain width sharp 0.57 oct, broad 2.83 oct; atten 10 at 10 kHz: -8.372 dB at f, -12.547 dB at 20 kHz, -0.264 dB at 1 kHz
processed vs design max |difference| 0.00000 dB
blocks 512 / 1 / 37 / 256: identical
high boost 3 kHz -> 16 kHz (+16 dB): largest envelope step per 1 ms 1.543 dB
===============================================================================
All tests passed (28 assertions in 7 test cases)
```
Criterios: neutro bit a bit; escalas ±0,001 dB (DC) y ±0,01 dB (procesado en f); joroba > +0,5 dB por debajo del valle < −2,5 dB; ancho ancho > 2,5× estrecho; atenuación aguda −8 ± 0,5 dB en f y > −0,6 dB a 1 kHz; curva procesada < 0,01 dB; bloques idénticos; paso de envolvente < 2 dB por ms.

## ASan + UBSan
Mismas pruebas con `-O1 -fsanitize=address,undefined`: 7/7, sin informes.

## Render (Benchmarks/pgm_render)
`results/program.csv`: graves 60 Hz con boost 5 y atten 0–10; realce agudo 10 kHz con bandwidth 0 / 5 / 10; gráfica `Documentation/program.png`.

## CPU (Benchmarks/pgm_bench, results/bench.csv)
Estéreo, bloques de 256, las cuatro secciones activas.
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
all_sections,44100,18.1,0.080
all_sections,48000,18.6,0.089
all_sections,96000,18.8,0.180
all_sections,192000,25.8,0.496
automated,44100,32.1,0.141
automated,48000,28.5,0.137
automated,96000,28.7,0.275
automated,192000,29.7,0.571
```

## pluginval
`pluginval --strictness-level 10` sobre el VST3 Linux: 4 pasadas, 4 SUCCESS.

## Pendiente
Prueba en DAW (K-001). Windows/macOS: compilación en CI.
