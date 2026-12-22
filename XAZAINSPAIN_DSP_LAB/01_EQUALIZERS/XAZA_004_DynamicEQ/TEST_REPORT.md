# TEST REPORT — XAZA Dynamic EQ 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 7/7 OK, 16 aserciones
Salida literal:
```
Randomness seeded to: 2009794163
no band on: output == input bit for bit: yes
dynamic bell 1 kHz, threshold -30, input -40 dBFS: output == input bit for bit: yes
5 static bands: max |measured - design| 20 Hz .. 16 kHz = 0.00000 dB
range -12.0, ratio 4:1, sine -20 dBFS: band gain -5.278 dB, formula -5.242 dB
range -12.0, ratio 4:1, sine -10 dBFS: band gain -12.000 dB, formula -12.000 dB
range -12.0, ratio 4:1, sine -26 dBFS: band gain -1.019 dB, formula -0.995 dB
range  +6.0, ratio 2:1, sine -16 dBFS: band gain +5.519 dB, formula +5.495 dB
range  +6.0, ratio 2:1, sine -6 dBFS: band gain +6.000 dB, formula +6.000 dB
100 Hz at -6 dBFS into a dynamic bell at 1 kHz (Q 2, threshold -30): offset 0.000 dB
attack 10 ms: 63 % of the range after 10.67 ms (detector 5 ms included); release 200 ms: 37 % after 217.3 ms
Side band, mid-only input at -10 dBFS: gain -0.000 dB
Side band, side-only input at -10 dBFS: gain -12.000 dB
bursts through two dynamic bands: blocks 512 / 1 / 37 / 256 give identical output: yes
All tests passed (16 assertions in 7 test cases)
```
Criterios: neutro bit a bit; curva estática < 0,001 dB; ganancia dinámica ±0,05 dB frente a la fórmula (con nivel del detector = pico − 3,01 dB); tono fuera de banda > −0,5 dB; ataque 8–20 ms y release 190–230 ms (detector incluido); Side ±0,0001 / ±0,05 dB; bloques idénticos.

## ASan + UBSan
Mismas pruebas con `-O1 -fsanitize=address,undefined`: 7/7, sin informes. Además 20 000 bloques con todos los parámetros aleatorios en cada bloque (programa de fuzz con ASan/UBSan): sin informes ni valores no finitos.

## Render (Benchmarks/dyq_render)
`results/dynamic_bell.csv`: tono de 3,15 kHz que alterna −40 / −10 dBFS cada 0,5 s en una campana dinámica; gráfica `Documentation/dynamic_bell.png` (ganancia medida y fórmula de estado estable).

## CPU (Benchmarks/dyq_bench, results/bench.csv)
Estéreo, bloques de 256, 6 bandas activas.
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
static,44100,42.5,0.187
static,48000,49.8,0.239
static,96000,64.8,0.622
static,192000,71.2,1.367
dynamic3,44100,191.1,0.843
dynamic3,48000,191.3,0.918
dynamic3,96000,185.8,1.784
dynamic3,192000,184.7,3.546
dynamic5_ms,44100,197.4,0.871
dynamic5_ms,48000,198.1,0.951
dynamic5_ms,96000,195.3,1.875
dynamic5_ms,192000,171.5,3.292
```

## pluginval
`pluginval --strictness-level 10` sobre el VST3 Linux (Release): 5 pasadas SUCCESS de 6. La primera terminó con un fallo de segmentación durante "Fuzz parameters"; con la misma semilla (0x618e67) pasó dos veces más. Con el VST3 compilado con AddressSanitizer (pluginval con libasan precargada): 3 de 3 SUCCESS, sin informes. Causa no encontrada; el mismo tipo de fallo ocasional de pluginval en Linux se vio antes con otro plugin (MB4). Ver K-019.

## Pendiente
Prueba en DAW (K-001). Windows/macOS: compilación en CI.
