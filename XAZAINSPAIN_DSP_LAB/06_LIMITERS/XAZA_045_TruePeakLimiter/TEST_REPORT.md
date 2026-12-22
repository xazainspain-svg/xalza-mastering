# TEST REPORT — XAZA True Peak Limiter 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor, 4 núcleos). Todo lo de este informe es **MEDIDO** salvo que se indique.

## Pruebas del motor (Tests/EngineTests.cpp) — 8/8 OK, 959 848 aserciones
| Prueba | Criterio | Resultado |
|---|---|---|
| Latencia | pico de correlación = latencia anunciada (44,1/48/96 kHz, 1x/2x/4x, lookahead 0,5/2/5 ms); 1x bit a bit | OK; 526 / 551 / 863 muestras |
| Techo true peak | TP (16x, 128 tomas) ≤ techo; 7 señales × 3 fs × 3 factores × drive 6/18 dB × techo −1/−0,1 | OK, peor caso **0,068 dB** bajo el techo. Además, barrido de 40 semillas de ruido rosa con +18 dB a 1x (44,1/48 kHz): peor caso 0,078 dB bajo el techo |
| Independencia de bloque | bloques 1, 37, 512, 4096 idénticos bit a bit | OK |
| THD con ~1 dB de reducción (release 200 ms) | < −100 dB a 1 kHz, < −65 dB a 100 Hz | 1 kHz: −175,3 (1x), −153,5 (2x), −150,0 (4x); 100 Hz: −71,3 / −71,1 / −71,1 dB |
| Link estéreo | 0 %: canal bajo intacto bit a bit; 100 %: misma ganancia | OK; diferencia L/R 0,0000 dB |
| Release adaptativo | THD de 55 Hz con ~6 dB GR, release 30 ms | 0 %: −29,1 dB; 100 %: −38,3 dB. Recuperación tras un pico aislado de 5 ms: 91,7 ms vs 100,0 ms |
| Automatización (lookahead, release, techo, input cada 75 bloques) | salto máx. < 1,25 × el de un seno puro al techo; TP ≤ −1 | 0,0166 vs 0,0175; OK |
| Delta / gain match / NaN | delta = 0 bajo el techo; gain match = entrada retrasada (±1e−6); salida finita | OK |

Nota (MEDIDO): con la métrica "desviación típica de la reducción en ventanas de 50 ms" sobre material denso, el modo adaptativo **no** reduce el bombeo (0,37 → 0,41 dB). Su efecto medido es menos distorsión en graves con la misma recuperación. No se afirma "anti-bombeo".

## Incidencia corregida (CI Windows, bcd1622)
Con el generador de ruido de MSVC (otra secuencia aleatoria) el caso 1x / +18 dB / ruido rosa superó el techo en +0,04 dB. Causa: el detector 8x de la guarda puede quedarse hasta 0,17 dB corto con contenido cerca de Nyquist y el margen era 0,10 dB. Corrección: margen de guarda 0,18 dB, etapa principal a −0,20 dB y, en 1x, detector true peak 8x en la etapa principal (latencia +16 muestras).

## Sanitizers
ASan + UBSan (GCC, -O1) sobre las 8 pruebas del motor: **limpio** en 1.0.0 inicial (8 pruebas) y repetido tras el ajuste de márgenes (7 pruebas; la de techo, muy larga bajo ASan, se ejecuta sin sanitizer).

## pluginval 1.0.4
Nivel 10, Linux, Xvfb, con pruebas de interfaz: **SUCCESS**.

## CPU (Benchmarks/results/cpu_benchmark.csv; estéreo, bloques de 256, ~6 dB GR)
| fs | 1x | 2x | 4x |
|---|---|---|---|
| 44,1 kHz | 2,66 % | 2,73 % | 3,37 % |
| 48 kHz | 2,71 % | 2,90 % | 3,73 % |
| 96 kHz | 5,77 % | 6,06 % | 7,82 % |

## No verificado
- Prueba en DAW Windows/macOS (pendiente del usuario).
- Comparación con limitadores comerciales (no disponibles).
