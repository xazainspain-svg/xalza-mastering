# TEST REPORT — XAZA Parallel Dyn EQ 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 8/8 OK, 16 aserciones
Salida literal:
```
Randomness seeded to: 1629915372
neutral: bit-exact
bell    60 Hz -12.0 dB: processed -12.0000 dB
bell    60 Hz  -3.0 dB: processed -3.0000 dB
bell    60 Hz  +6.0 dB: processed +6.0000 dB
bell    60 Hz +12.0 dB: processed +12.0000 dB
bell  1000 Hz -12.0 dB: processed -12.0000 dB
bell  1000 Hz  -3.0 dB: processed -3.0000 dB
bell  1000 Hz  +6.0 dB: processed +6.0000 dB
bell  1000 Hz +12.0 dB: processed +12.0000 dB
bell  8000 Hz -12.0 dB: processed -12.0000 dB
bell  8000 Hz  -3.0 dB: processed -3.0000 dB
bell  8000 Hz  +6.0 dB: processed +6.0000 dB
bell  8000 Hz +12.0 dB: processed +12.0000 dB
low shelf -9 / high shelf +9: at DC -9.0000 dB, at Nyquist +9.0000 dB
low shelf +9 / high shelf -9: at DC +9.0000 dB, at Nyquist -9.0000 dB
gain at 2 kHz: band 2 alone +6.000 dB; with band 1 at -12 dB: parallel +5.108 dB, series +4.540 dB
tone -40.0 dBFS: band gain +2.000 dB (want +2.000), offset +0.000 dB
tone -24.0 dBFS: band gain -0.026 dB (want +0.007), offset -2.027 dB
tone -12.0 dBFS: band gain -7.000 dB (want -7.000), offset -9.000 dB
main 1 kHz -30 dBFS: key 1 kHz -6 dBFS -12.000 dB; key -80 dBFS -0.000 dB; key 100 Hz -30 dBFS -0.000 dB
solo bell 1 kHz Q 2: tone at 1 kHz +0.000 dB, tone at 100 Hz -25.96 dB
comp, tone -30.0 dBFS: gain +2.000 dB (want +2.000)
comp, tone -12.0 dBFS: gain -0.278 dB (want -0.242)
comp, tone  -3.0 dBFS: gain -7.028 dB (want -6.992)
blocks 512 / 1 / 37 / 256: identical
===============================================================================
All tests passed (16 assertions in 8 test cases)
```
Criterios: neutro bit a bit; campanas y estanterías < 0,01 dB; en paralelo la banda vecina mueve el centro menos que en serie; dinámica < 0,1 dB frente a la fórmula; sidechain: clave en banda < −11,9 dB, clave silenciosa < 0,01 dB, clave fuera de banda > −1 dB; solo 0 dB en f y < −24 dB una década abajo; compresor < 0,1 dB; bloques idénticos.

## ASan + UBSan
Mismas pruebas con `-O1 -fsanitize=address,undefined`: 8/8, sin informes.

## Render (Benchmarks/pde_render)
`results/parallel.csv` (paralelo frente a serie) y `results/dynamic.csv` (ganancia dinámica en el tiempo); gráfica `Documentation/parallel_dynamic.png`.

## CPU (Benchmarks/pde_bench, results/bench.csv)
Estéreo, bloques de 256, 6 bandas activas.
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
static,44100,60.6,0.267
static,48000,56.5,0.271
static,96000,58.7,0.564
static,192000,69.2,1.328
dynamic3,44100,59.8,0.264
dynamic3,48000,59.6,0.286
dynamic3,96000,59.5,0.571
dynamic3,192000,58.8,1.130
dynamic5_ms_comp,44100,63.1,0.278
dynamic5_ms_comp,48000,62.9,0.302
dynamic5_ms_comp,96000,63.9,0.614
dynamic5_ms_comp,192000,62.7,1.205
```

## pluginval
`pluginval --strictness-level 10` sobre el VST3 Linux: 12 pasadas, 10 SUCCESS. Las 2 que fallaron se cortaron durante "Fuzz parameters" sin mensaje de error, ambas como primera pasada de una tanda lanzada mientras compilaban otros procesos; 6 pasadas seguidas sin carga: 6 SUCCESS. Mismo síntoma que K-019 (004, del que parte el código del procesador y editor). Registrado como K-020.

## Pendiente
Prueba en DAW (K-001). Windows/macOS: compilación en CI. K-020.
