# TEST REPORT — XAZA Master Suite 1.0.0

Entorno: Linux x64, GCC (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 5/5 OK (20 aserciones)
```
[MEDIDO] module latencies @48k: EQ 0, Dyn 0, Multi 0, Sat 63, Image 0, Limit 551; total 614 (engine reports 614)
[MEDIDO] all modules off, shuffled slots: max difference to input delayed 614 = 0
[MEDIDO] EQ        alone in the suite vs standalone engine: max difference 0 (signal rms 0.195)
[MEDIDO] DYNAMICS  alone in the suite vs standalone engine: max difference 0 (signal rms 0.068)
[MEDIDO] MULTIBAND alone in the suite vs standalone engine: max difference 0 (signal rms 0.060)
[MEDIDO] SATURATE  alone in the suite vs standalone engine: max difference 0 (signal rms 0.182)
[MEDIDO] IMAGE     alone in the suite vs standalone engine: max difference 0 (signal rms 0.207)
[MEDIDO] LIMIT     alone in the suite vs standalone engine: max difference 0 (signal rms 0.282)
[MEDIDO] EQ->SAT vs engines composed: 0; SAT->EQ vs composed: 0; the two orders differ by up to 0.246
[MEDIDO] slots {IMAGE, IMAGE, -, EQ, EQ, -} -> order IMAGE EQ DYNAMICS MULTIBAND SATURATE LIMIT; DYN active 0
[MEDIDO] all modules on, limiter last at -1 dBTP, +12 dB into it: output true peak -1.459 dBTP, sample peak -1.459 dBFS, short-term -9.54 LUFS
[MEDIDO] order change: largest sample step in the 20 ms around it 0.2435 vs 0.8786 elsewhere; output at the swap point 0.0000; order now LIMIT first; finite 1
[MEDIDO] blocks 512 vs 37 (all modules on): max difference 0
```
## Render (Benchmarks/results/render.csv, Documentation/curves.png)
Cadena por defecto, ruido a −18 dBFS RMS aprox., 20 s: con 0/3 dB al limitador no limita (−16,58 / −13,58 LUFS); de +6 a +18 dB el true peak queda en −1,178 … −1,133 dBTP con −1,1 … −13,1 dB de reducción.

## Sanitizers
ASan + UBSan (GCC, -O1): 5/5, sin informes.

## pluginval
Nivel 10, Linux, Xvfb, proceso aparte y `--validate-in-process`: **SUCCESS** en ambos.

## CPU (Benchmarks/results/bench.csv; estéreo, bloques de 256)
Todos los módulos corren siempre: 16,9 % @44,1, 15,9 % @48, 23,6 % @96, 42,1 % @192 kHz de un núcleo (igual con la cadena por defecto).

## No verificado
- Escucha y prueba en DAW, pendiente del usuario.
