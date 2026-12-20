# ENVIRONMENT — inspección del 2026-12-20

| Elemento | Encontrado | Estado |
|---|---|---|
| Sistema | Contenedor Linux x86-64 (kernel 6.18), Intel Xeon 2,3 GHz, 4 hilos | Desarrollo y pruebas aquí |
| Compilador | GCC 13.3 (también Clang) | OK |
| CMake / Ninja | 3.28.3 / sí | OK |
| JUCE | 9.0.7 (clonado; los proyectos lo descargan con FetchContent) | OK |
| VST3 SDK | el incluido en JUCE 9.0.7 | OK |
| Git | sí; repositorio xazainspain-svg/xalza-mastering | OK |
| Python | 3.13 + NumPy 2.5, SciPy 1.18, Matplotlib (instalados con pip en el contenedor) | OK |
| Catch2 | 3.7.1 vía FetchContent | OK |
| pluginval | 1.0.4 Linux (GitHub releases) + Xvfb para pruebas de interfaz | OK |
| Windows 11 + Visual Studio Build Tools | **No disponible aquí** | Compilación Windows en GitHub Actions (lab-precision-clip.yml); prueba en DAW pendiente en el equipo del usuario |
| macOS / AU | No disponible aquí | CI macOS (universal arm64+x86_64, AU incluido) |
| DAWs (FL Studio, Live 12, REAPER, Studio One, Cubase) | No disponibles | Bloqueo registrado en KNOWN_ISSUES |
| Plugins comerciales de referencia | No instalados / sin licencia | Caja negra no realizada (RESEARCH.md) |
