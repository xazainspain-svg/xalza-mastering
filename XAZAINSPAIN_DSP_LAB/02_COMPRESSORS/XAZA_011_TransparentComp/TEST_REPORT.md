# TEST REPORT — XAZA Transparent Comp 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor, 4 núcleos). Todo es **MEDIDO** salvo que se indique. Señales de prueba con generador LCG propio (idénticas en MSVC/Clang/GCC).

## Pruebas del motor (Tests/EngineTests.cpp) — 9/9 OK, 600 106 aserciones
| Prueba | Criterio | Resultado |
|---|---|---|
| Latencia y transparencia | latencia 0; bajo umbral+rodilla y con mix 0, salida bit a bit = entrada | OK |
| Curva estática | ganancia medida vs teórica (−60…0 dBFS, detectores pico y RMS) < 0,1 dB | peor 0,0485 dB |
| Constantes de tiempo | 63 % en dB = valor ajustado | ataque 1/10/50 → 1,000/10,000/50,000 ms; release 50/300 → 49,98/299,98 ms |
| Auto Release | recuperación a −1 dB tras 18 dB GR | Auto 0 %: 231 ms tras 20 ms y tras 2 s; Auto 100 %: 231 ms tras 20 ms, 1153 ms tras 2 s |
| THD | 1 kHz −6 dBFS, umbral −18, ratio 2, 10/150 ms | detector pico −73,5 dB; RMS −117,1 dB |
| Independencia de bloque | bloques 1, 37, 512, 4096 idénticos bit a bit | OK |
| Automatización | salto máx. < 1,25 × el de un seno puro | 0,0131 vs 0,0142 |
| Link / M/S / SC HPF | link 100 % misma GR; M/S reconstruye; 40 Hz −6 dBFS con HPF 200 Hz no comprime | L −11,807 / R −11,806 dB; GR −17,34 dB sin HPF → −0,02 dB con HPF |
| Delta / auto makeup / NaN | delta = salida − entrada; auto makeup = −½ ganancia estática a 0 dBFS; salida finita | OK |

## Sanitizers
ASan + UBSan (GCC, -O1) sobre las 9 pruebas: **limpio**.

## pluginval 1.0.4
Nivel 10, Linux, Xvfb, con pruebas de interfaz: **SUCCESS**.

## CPU (Benchmarks/results/cpu_benchmark.csv; estéreo, bloques de 256)
| fs | básico | todo activo |
|---|---|---|
| 44,1 kHz | 0,42 % | 0,41 % |
| 48 kHz | 0,46 % | 0,45 % |
| 96 kHz | 0,93 % | 0,91 % |

## Demostración (Documentation/auto_release_demo.png)
`Benchmarks/tcomp_render`: GR cada 5 ms para pad + acorde sostenido + golpes, Auto 0 % y 100 % (CSV en `Benchmarks/results/auto_release_demo.csv`). Con Auto 100 % la reducción se mantiene tras el acorde sostenido; en los golpes cortos es idéntica.

## No verificado
- Prueba en DAW Windows/macOS (pendiente del usuario). CI Win/mac: ver workflow lab-transparent-comp.
- Comparación de escucha con compresores comerciales (no disponibles).
