# TEST_REPORT — XAZA PRECISION EQ 1.3.0

Fecha: 2026-12-21 · Entorno: contenedor Linux x86-64 (Intel Xeon 2,3 GHz), GCC 13.3, CMake 3.28, JUCE 9.0.7.
Todo es **MEDIDO** y reproducible (`Tests/EngineTests.cpp` con `XAZA_REPORT=1`, `Benchmarks/`).
Windows/macOS: compilación, pruebas y pluginval en CI; **sin prueba en DAW todavía**.

## 1. Resumen
| Comprobación | Resultado |
|---|---|
| Pruebas del motor (Catch2) | **18/18 grupos OK** (1.0.0: 9, 1.1.0: 12, 1.2.0: 16) |
| Pruebas de XazaDSP Core 1.1 | **19/19 grupos OK** |
| pluginval 1.0.4, nivel 10, en proceso, con editor (Xvfb), 44,1/48/96 kHz × bloques 64–1024 | **SUCCESS** (VST3 Linux) |
| AddressSanitizer + UBSan (motor y Core) | ver §6 |
| Curva mostrada vs respuesta al impulso medida (8 bandas de todos los tipos) | **máx. 2,2·10⁻⁷ dB** |
| Ajustes neutros (24 bandas a 0 dB) | **salida idéntica bit a bit** |
| Salida con bloques 1/7/333/512/1024 (y con automatización 1/16/64/512/1024), con 2 bandas dinámicas | **idéntica bit a bit** |
| Latencia | **0 muestras**; con alguna banda Resonance: 1024 (44,1/48 kHz), 2048 (96 kHz), notificada al host |

## 2. Fidelidad al prototipo analógico (error máximo 20 Hz–20 kHz, dB) — `Benchmarks/results/response_error.csv`
| Caso | 44,1 kHz XAZA | 44,1 kHz bilineal | 48 kHz XAZA | 48 kHz bilineal |
|---|---|---|---|---|
| Bell +12 dB Q1 @ 10 kHz | 0,68 | 3,82 | 0,63 | 3,30 |
| Bell +12 dB Q1 @ 16 kHz | 1,29 | 7,85 | 1,00 | 6,05 |
| Bell −9 dB Q4 @ 12 kHz | 0,24 | 2,48 | 0,20 | 2,08 |
| High shelf +6 dB @ 8 kHz | 0,06 | 0,47 | 0,05 | 0,40 |
| High shelf −6 dB @ 16 kHz | 0,37 | 1,75 | 0,23 | 1,49 |
| Low shelf +6 dB @ 100 Hz | 0,00 | 0,00 | 0,00 | 0,00 |

Cortes (donde la respuesta analógica es > −12 dB): High Cut 24 dB/oct @ 10 kHz 0,38 dB (44,1 k) / 0,27 dB (48 k);
Low Cut 12 dB/oct @ 5 kHz 0,004 dB; Tilt 0,008 dB. Gráfica: `Documentation/response_vs_analog.png`.
Límite conocido: el error crece en campanas estrechas por encima de ~15 kHz a 44,1 kHz (IMPROVEMENTS.md I-1).

## 3. Clics y automatización
- Salto 0 → +12 dB (campana 1 kHz sobre tono de 1 kHz): energía por encima de 4 kHz **−115 dB** respecto al tono.
- 2 s de cambios aleatorios cada 50 ms de ganancia, frecuencia, tipo, pendiente, ruta y on/off: paso máximo entre
  muestras 0,050 frente al límite de una señal lisa de igual pico 0,164 → sin discontinuidades.

## 3b. Modo dinámico (1.1)
| Prueba | Esperado | Medido |
|---|---|---|
| Tono −6 dBFS en el centro de una campana dinámica (umbral −20, 4:1, rango −12) | −10,5 dB | **−10,51 dB** |
| Igual con rango −6 | −6 dB | −6,0 ± 0,3 dB (pasa) |
| Realce (rango +5, 2:1) | +5 dB (limitado por rango) | **+5,00 dB** |
| Tono a 200 Hz con la banda en 2 kHz | 0 dB | < 0,2 dB (pasa) |
| Señal por debajo del umbral | idéntica a la banda estática | **bit a bit** |
| Ráfagas −40/−6 dBFS cada 100 ms, ataque 1 ms y 10 ms: energía añadida > 6 kHz | — | **−126 / −128 dB** re entrada |

## 3c. Modo Resonance (1.2)
| Prueba | Resultado (MEDIDO) |
|---|---|
| Impulso con banda Resonance activa (sin exceso), 44,1/48/96 kHz | salida = entrada retrasada exactamente N; error máximo **0** (float) |
| Seno 3 kHz (−10,5 dBFS) + ruido, banda 3 kHz Q 0,7, sens 6, ratio 20, profundidad 9 dB | **−8,99 dB** |
| Seno 300 Hz con la banda en 8 kHz Q 2 (fuera de región) | **−0,009 dB** |
| Banda Resonance en Side con señal mono | salida = entrada retrasada (error < 1e-5) |
| Desactivar el modo | vuelve a latencia 0 y salida **idéntica bit a bit** a la entrada |
| Demo `Benchmarks/reso_demo.cpp` (ruido oscurecido + tonos 2,2/3,6/6,1 kHz; banda 3,5 kHz Q 0,5, sens 3, ratio 8, prof. 9) | tonos −3,8 / −8,8 / −5,9 dB; ruido fuera de los tonos 2–8 kHz −0,28 dB, 100 Hz–1 kHz −0,04 dB (`resonance_demo.csv`, `Documentation/resonance_demo.png`) |
| Sin promedio de potencia (prueba descartada) | el ruido 2–8 kHz bajaba −0,89 dB → se añadió promedio de 25 ms |

## 3d. Seguimiento de armónicos (1.3)
| Prueba | Resultado (MEDIDO) |
|---|---|
| Diente de sierra de banda limitada 45–440 Hz, 44,1/48/96 kHz | error ≤ **1,8 cents** |
| 880 Hz / 1200 Hz | ≤ **3,5 / 5,7 cents** (resolución de retardo a ~12 kHz) |
| Banda Bell −12 dB Q 8, Track, armónico 2; sierra 200 Hz → 300 Hz (fase continua) | tono 200,03 / 300,09 Hz; H2 **−12,00 dB** en ambos; H3 −0,35 dB (falda de la campana) |
| Silencio tras el tono | tono mantenido (300 Hz), salida finita |

## 4. Auto gain (ruido rosa 20 s, BS.1770 integrado)
| Ajuste | Compensación | ΔLUFS |
|---|---|---|
| High shelf +6 dB @ 3 kHz | −3,70 dB | +0,13 |
| Low shelf −6 dB @ 150 Hz + bell +4 dB @ 2,5 kHz | −1,28 dB | −0,01 |
| Low cut 24 dB/oct @ 120 Hz + tilt +4 dB | −0,78 dB | +0,06 |

## 5. CPU (`Benchmarks/results/cpu_benchmark.csv`, % de un núcleo, estéreo, una banda automatizada)
| | 48 kHz | 96 kHz |
|---|---|---|
| Bandas apagadas | 0,06 | 0,13 |
| 8 campanas | 0,51 | 0,81 |
| 6 campanas + 2 cortes de 96 dB/oct | 0,72 | 1,20 |
| Igual, alternando mid/side | 0,48 | 0,96 |
| 24 campanas | 1,00 | 2,17 |
| 24 campanas dinámicas | 2,73 | 6,36 |
| 4 campanas + 4 bandas Resonance | 1,54 | 4,26 |
| 8 bandas Resonance en las 5 rutas | 2,38 | 6,30 |
| 8 campanas, 4 siguiendo el tono (1.3) | 1,43 | 1,89 |

Medidas en contenedor compartido: varían entre ejecuciones (p. ej. 8 Resonance a 48 kHz: 2,38–4,01 % en 3 ejecuciones).

## 6. Sanitizers
AddressSanitizer + UndefinedBehaviorSanitizer (GCC, Debug -O1), 2026-12-21: motor 9/9 grupos y Core 19/19 grupos OK, **sin informes**. 1.2.0: motor 16/16 grupos, **sin informes**. 1.3.0: motor 18/18 grupos, **sin informes**.
