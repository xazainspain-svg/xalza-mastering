# TEST REPORT — XAZA Phase EQ 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 7/7 OK, 28 aserciones
Salida literal:
```
Randomness seeded to: 1306773694
Minimum: latency 0 samples, max |out - delayed in| = 1.49e-08
Linear: latency 4352 samples, max |out - delayed in| = 1.49e-08
Mixed: latency 4352 samples, max |out - delayed in| = 1.49e-08
Minimum: max |measured - design| over 50 Hz .. 15 kHz = 0.0000 dB
Linear: max |measured - design| over 50 Hz .. 15 kHz = 0.0022 dB
Mixed 50 %: max |measured - design| over 50 Hz .. 15 kHz = 0.0052 dB
blend 0.0: max |phase - (blend * minimum phase + delay 4352)| = 0.0000 rad from 200 Hz up, 0.0000 rad at 50-120 Hz
blend 0.5: max |phase - (blend * minimum phase + delay 4352)| = 0.0015 rad from 200 Hz up, 0.0583 rad at 50-120 Hz
blend 1.0: max |phase - (blend * minimum phase + delay 4352)| = 0.0030 rad from 200 Hz up, 0.1158 rad at 50-120 Hz
Minimum: max |phase - IIR design phase| = 4.65e-08 rad, latency 0
ringing energy before the impulse (relative to all ringing): Linear -3.03 dB, Mixed 50 % -9.05 dB, Mixed 100 % -44.61 dB, Minimum -400 dB
Minimum, Mid bell +9 dB @1 kHz: mid gain 9.000 dB, side gain 0.0000 dB
Linear, Mid bell +9 dB @1 kHz: mid gain 9.000 dB, side gain 0.0000 dB
Minimum: blocks 512 / 1 / 37 / 256 with a change at 6000 samples give identical output: yes
Linear: blocks 512 / 1 / 37 / 256 with a change at 6000 samples give identical output: yes
Mixed: blocks 512 / 1 / 37 / 256 with a change at 6000 samples give identical output: yes
44100 Hz: FIR 8192 taps, latency Linear/Mixed 4352 samples (98.7 ms), Minimum 0
48000 Hz: FIR 8192 taps, latency Linear/Mixed 4352 samples (90.7 ms), Minimum 0
96000 Hz: FIR 16384 taps, latency Linear/Mixed 8704 samples (90.7 ms), Minimum 0
192000 Hz: FIR 32768 taps, latency Linear/Mixed 17408 samples (90.7 ms), Minimum 0
All tests passed (28 assertions in 7 test cases)
```
Criterios: neutro < 1e-6; magnitud < 0,001 dB (Minimum) y < 0,05 dB (FIR); fase < 0,01 rad desde 200 Hz y < 0,15 rad a 50–120 Hz; pre-eco Linear > −4 dB, cada paso de Blend al menos 3/6 dB menor, Minimum nulo; M/S ±0,02/0,001 dB; bloques idénticos; latencia = N/2 + N/32.

## ASan + UBSan
Mismas pruebas con `-O1 -fsanitize=address,undefined`: 7/7, sin informes.

## Render (Benchmarks/phq_render)
`results/impulse_responses.csv`: respuesta al impulso de una campana +12 dB, Q 6, 200 Hz en los cuatro comportamientos; gráfica `Documentation/phase_modes_impulse.png`.

## CPU (Benchmarks/phq_bench, results/bench.csv)
Estéreo, bloques de 256, 4 bandas (una Mid, una Side). `_automated` = ganancia de una banda en movimiento continuo.
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
minimum,44100,43.0,0.190
minimum,48000,41.4,0.199
minimum,96000,43.0,0.413
minimum,192000,28.4,0.545
linear,44100,299.9,1.323
linear,48000,328.4,1.576
linear,96000,418.6,4.019
linear,192000,376.7,7.233
mixed,44100,447.2,1.972
mixed,48000,475.2,2.281
mixed,96000,512.1,4.917
mixed,192000,510.0,9.792
minimum_automated,44100,86.3,0.381
minimum_automated,48000,79.4,0.381
minimum_automated,96000,79.0,0.759
minimum_automated,192000,55.0,1.056
linear_automated,44100,2652.7,11.697
linear_automated,48000,1999.5,9.598
linear_automated,96000,2463.4,23.648
linear_automated,192000,2455.1,47.137
mixed_automated,44100,2839.2,12.520
mixed_automated,48000,2757.2,13.235
mixed_automated,96000,3143.0,30.173
mixed_automated,192000,3302.7,63.411
```

## pluginval
`pluginval --strictness-level 10` sobre el VST3 Linux: SUCCESS.

## Pendiente
Prueba en DAW (K-001). Windows/macOS: compilación en CI.
