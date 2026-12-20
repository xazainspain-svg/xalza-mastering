# XAZAINSPAIN DSP LAB

Laboratorio de desarrollo de **XAZAINSPAIN AUDIO TECHNOLOGIES**: un plugin por herramienta, todos sobre la biblioteca
compartida **XazaDSP Core**, con investigación, pruebas medibles y empaquetado reproducible.

Estado actual: ver `PROJECT_STATUS.md` · plan: `MASTER_PLAN.md` · siguiente paso: `NEXT_TASK.md`.

| Carpeta | Contenido |
|---|---|
| 00_CORE | XazaDSP Core (C++20, solo cabeceras, sin dependencias) + pruebas Catch2 |
| 01–10 | proyectos por familia (01_EQUALIZERS … 10_MASTERING_SUITE) |
| 11_TEST_SIGNALS | generador de señales de referencia (`gen_signals.py`) |
| 12_BENCHMARKS | resultados agregados |
| 13_DOCUMENTATION | documentación transversal |
| 14_BUILD_SYSTEM | empaquetado ZIP + manifiesto SHA-256 |
| 15_RELEASES | ZIP generados (no se versionan en git; se publican en la carpeta del proyecto) |
| 16_ARCHIVES | versiones retiradas |

Relación con el resto del repositorio: la colección XAZA existente (`plugins/`, `modules/xalza_core`) sigue intacta.
El laboratorio es independiente; XazaDSP Core porta y reescribe sin JUCE los algoritmos ya auditados de `xalza_core`.
