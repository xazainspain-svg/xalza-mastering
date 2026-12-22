# TEST REPORT — XAZA Step EQ 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 7/7 OK, 19 aserciones
Salida literal:
```
Randomness seeded to: 36584330
Linked: all gains 0, filters off: output == input bit for bit: yes
Dual: all gains 0, filters off: output == input bit for bit: yes
Mid/Side: all gains 0, filters off: output == input bit for bit: yes
Constant Q: 7 sections on, max |measured - design| 20 Hz .. 18 kHz = 0.00000 dB
Proportional Q: 7 sections on, max |measured - design| 20 Hz .. 18 kHz = 0.00000 dB
105 mid-bell steps (gain -16 .. +16, 200 Hz .. 8 kHz, Q 0.35 .. 4): max |gain at centre - step| = 0.000000 dB
gain 0.3 dB is stored as 0.5 dB, 15.8 as 16.0, 20 as 16.0
+3 dB @1 kHz, Q 1: half-gain width constant 1.389 oct, proportional 1.126 oct (Q x 1.25)
Proportional Q: the bell narrows with gain as Q (1 + |g| / 12)
+12 dB @1 kHz, Q 1: half-gain width constant 1.389 oct, proportional 0.715 oct (Q x 2.00)
HPF 100 Hz: -3.01 dB at 100 Hz, slope 25 -> 12.5 Hz 12.03 dB/oct; LPF 10 kHz: -3.01 dB at 10 kHz
Dual, set B flat: right channel bit-exact: yes
Dual and Mid/Side: set B on the right / side channel only
Mid/Side, set A busy, set B flat, side-only input: output bit-exact: yes
Linked: blocks 512 / 1 / 37 / 256 with step changes at 6000 samples give identical output: yes
Dual: blocks 512 / 1 / 37 / 256 with step changes at 6000 samples give identical output: yes
Mid/Side: blocks 512 / 1 / 37 / 256 with step changes at 6000 samples give identical output: yes
All tests passed (19 assertions in 7 test cases)
```
Criterios: neutro bit a bit; curva < 0,001 dB; ganancia central < 0,001 dB; Q proporcional más estrecha (cociente > 1,7 a +12 dB); filtros −3,01 ± 0,05 dB y 12 ± 0,2 dB/oct; canales bit a bit; bloques idénticos.

## ASan + UBSan
Mismas pruebas con `-O1 -fsanitize=address,undefined`: 7/7, sin informes.

## Render (Benchmarks/stq_render)
`results/qlaw_curves.csv`: campana Mid 1 kHz Q 1 de +2 a +12 dB con Q constante y proporcional; gráfica `Documentation/qlaw_curves.png`.

## CPU (Benchmarks/stq_bench, results/bench.csv)
Estéreo, bloques de 256, 7 secciones activas en los dos juegos; `linked_stepping` cambia la frecuencia Mid cada 8 bloques.
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
linked,44100,27.1,0.119
linked,48000,26.7,0.128
linked,96000,30.5,0.293
linked,192000,31.2,0.598
dual,44100,26.3,0.116
dual,48000,26.6,0.128
dual,96000,31.2,0.300
dual,192000,30.5,0.585
midside,44100,29.7,0.131
midside,48000,29.6,0.142
midside,96000,34.6,0.332
midside,192000,40.0,0.768
linked_stepping,44100,86.1,0.380
linked_stepping,48000,80.9,0.388
linked_stepping,96000,104.7,1.005
linked_stepping,192000,120.4,2.312
```

## pluginval
`pluginval --strictness-level 10` sobre el VST3 Linux: SUCCESS.

## Pendiente
Prueba en DAW (K-001). Windows/macOS: compilación en CI.
