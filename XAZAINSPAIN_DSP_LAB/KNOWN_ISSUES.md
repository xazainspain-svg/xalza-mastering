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
| K-008 | Precision EQ | Mejora | Sin modo de fase lineal en 1.0.0 | Abierto en 001 — fase lineal/mixta disponible en 002 Phase EQ |
| K-009 | Precision EQ | Menor | Campanas estrechas > 15 kHz a 44,1 kHz se desvían hasta ~1,3 dB del analógico (bilineal: 7,9 dB) | Abierto — IMPROVEMENTS I-1 |
| K-010 | Precision EQ | Mejora | Modo espectral tipo supresor de resonancias no implementado; ubicación pendiente de decisión del usuario | Resuelto en 1.2.0 (modo Resonance) |
| K-012 | Precision EQ | A investigar | pluginval nivel 10 (Linux, Xvfb, con editor) terminó 1 vez con segfault durante "Fuzz parameters" en 1.3.0; 10 repeticiones posteriores (incl. misma semilla, bajo gdb) OK; ASan del motor limpio | Abierto — vigilar en CI Win/mac |
| K-011 | Precision EQ | Menor | Activar/desactivar el modo Resonance cambia la latencia (0 ↔ ~21 ms); el host la reajusta, con hueco/fundido de 5 ms; resolución gruesa en graves (fs/N ≈ 47 Hz) | Abierto — IMPROVEMENTS I-4 |
| K-013 | True Peak Limiter | Menor | Latencia 11,48 ms @48 kHz (filtro de sobremuestreo de 127 muestras también en 1x + 5 ms fijos) | Abierto — IMPROVEMENTS I-1 |
| K-014 | True Peak Limiter | Menor | Cambiar lookahead u oversampling reinicia la etapa principal; durante ~L muestras el techo lo sostiene solo la guarda | Abierto — medido sin sobrepasos en la prueba de automatización |
| K-015 | Transparent Comp | Menor | Sin sobremuestreo en la etapa de ganancia: con detector pico y ataques rápidos la THD sube (−73,5 dB a 1 kHz, 6 dB GR, 10/150 ms; RMS −117 dB) | Abierto — IMPROVEMENTS |
| K-016 | Multiband Saturator | Menor | CPU alta con 8x (≈19 % de un núcleo, 3 bandas @48 kHz) por el filtro único de 128 tomas por fase | Abierto — IMPROVEMENTS (multietapa) |
| K-017 | Multiband Saturator | Menor | 2x: aliasing −24 dBc con tonos agudos fuertes muy saturados (15 kHz, Hard 18 dB); cambiar nº de bandas o carácter no tiene fundido | Abierto — documentado |
| K-018 | Phase EQ | Menor | Linear/Mixed: el FIR se rediseña en el hilo de audio (≈10–13 % de un núcleo a 48 kHz mientras se automatiza); fase Mixed con error 0,06–0,12 rad por debajo de 120 Hz (ventana de 8192 tomas) | Abierto — IMPROVEMENTS |
| K-019 | Dynamic EQ | Menor | pluginval L10 (Linux): 1 fallo de segmentación en 9 pasadas durante Fuzz parameters; no se reproduce con la misma semilla ni con ASan (3/3 limpias) | Abierto — vigilar en CI Windows/macOS |
| K-020 | Parallel Dyn EQ | Menor | pluginval L10 (Linux): 2 cortes en 12 pasadas durante Fuzz parameters, sin mensaje, ambos con la máquina cargada; 6/6 seguidas sin carga OK. Comparte procesador/editor con 004 (K-019) | Abierto — vigilar en CI Windows/macOS |
| K-021 | Tube Stage MS | Menor | Alias con drives extremos +24/+24 y seno de 15 kHz a −3 dBFS: −48,5 dBc (con +12/+12: −94,6). ADAA de 1.er orden a 8x | Abierto — mejora posible: ADAA 2.º orden / 16x opcional |
| K-022 | Band Enhancer | Menor | Alias en banda aguda con drive +24: −68,9 dBc (15 kHz −6 dBFS, banda 15 kHz +12 dB); con +12: −106,4. 4x por CPU (8x: −88,5 dBc, 22 % CPU) | Abierto — mejora posible: modo HQ 8x opcional |
| K-023 | Band Enhancer | Menor | pluginval L10 (Linux): 1 corte (señal 11) en 10 pasadas durante Fuzz parameters con la máquina cargada (4 pluginval + compilación en paralelo); binario final 4/4 OK. Mismo patrón que K-019/K-020 | Abierto — vigilar en CI Windows/macOS |
| K-024 | Knee Clip | Menor | Guard On (recorte a tasa base para pico exacto) genera alias: 15 kHz −6 dBFS +12 → −22,9 dBc. Off por defecto (sobreimpulso +1,4 dB medido) | Abierto — mejora: guarda con lookahead corto |
| K-025 | Parallel EQ (007), Master Comp (019) | Mayor | Compartían PLUGIN_CODE con 015 (XPr1) y 025 (XMc1): el host podía confundir los plugins. Cambiados a XPa1 y XMa1 (instancias guardadas de 007/019 en proyectos antiguos no se reconocerán); añadido 14_BUILD_SYSTEM/check_plugin_codes.py al CI de Windows. Revalidado: 007 pluginval 1/1; 019 3/3 seguidas (1 corte de pluginval al abrir en frío con 5 pluginval arrancando a la vez, como K-023) | Resuelto |
| K-026 | Multiband Clip | Menor | Recorte final en cascada con los de banda: alias 15 kHz −6 dBFS +12 −79,3 dBc (solo bandas −97,2). Activo por defecto porque evita +8,87 dBFS de suma | Abierto — mejora: codo propio o 16x en esa etapa |
| K-027 | Zero Clip | Menor | Con oversampling 2x/4x/8x los filtros dejan pasar picos sobre el techo (1 kHz +18 dB, techo −6: −3,2…−4,3 dBFS de muestra). Off es exacto. Cambiar el modo cambia la latencia (aviso al host; algunos DAW solo la aplican al parar/reproducir: NO VERIFICADO) | Abierto — mejora: guarda de pico opcional |
| K-028 | Phase EQ (002), Step EQ (003), Precision Comp (015) | Menor | Tests/benchmark usaban literales compuestos `(const char*[]){...}[i]` (extensión GNU): MSVC no compila los tests en CI Windows (el plugin sí). Cambiados a std::vector; todos los tests/benchmarks del laboratorio pasan g++ -pedantic-errors. lab-master-comp Windows: error interno de MSVC (C1001) al compilar juceaide de JUCE, no del código del plugin | Resuelto (pendiente confirmar en CI) |
