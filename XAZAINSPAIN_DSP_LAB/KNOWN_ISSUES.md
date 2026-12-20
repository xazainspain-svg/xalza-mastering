# KNOWN ISSUES — XAZAINSPAIN DSP LAB

| ID | Proyecto | Severidad | Descripción | Estado |
|---|---|---|---|---|
| K-001 | Todos | Bloqueo de entorno | Sin Windows 11 ni DAWs en el entorno de desarrollo: no hay prueba en FL Studio, Live 12, REAPER, Studio One ni Cubase | Abierto — requiere al usuario |
| K-002 | Todos | Bloqueo de entorno | Plugins comerciales de referencia no instalados: sin análisis de caja negra; equivalencia no validada | Abierto |
| K-003 | Core | Menor | `ScopedNoDenormals` solo actúa en x86 (SSE). En ARM (Apple Silicon) depende de que los estados sean double | Abierto — añadir FPCR en ARM |
| K-004 | Core | Menor | SIMD solo por autovectorización (`dot()` con 8 sumas parciales); sin intrínsecos explícitos | Abierto (rendimiento suficiente, ver BENCHMARK_RESULTS) |
| K-005 | Precision Clip | Menor | Latencia de 295 muestras a 48 kHz también en 1x | Abierto — decisión de producto (IMPROVEMENTS I-5) |
| K-006 | Precision Clip | Menor | Si el host entrega bloques mayores que los anunciados, el búfer del bypass se redimensiona en el hilo de audio | Abierto (no ocurre en hosts conformes) |
| K-007 | Licencias | Comercial | Vender binarios JUCE cerrados requiere licencia JUCE adecuada; confirmar también la licencia del VST3 SDK incluido | Abierto — antes de vender |
