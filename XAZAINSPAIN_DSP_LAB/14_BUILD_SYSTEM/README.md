# 14_BUILD_SYSTEM
- `package.py` — ZIP por plugin y ZIP maestro con MANIFEST.json (SHA-256, versión, estado de validación). Solo incluye archivos versionados en git y binarios reales pasados con `--binary`.
- CI: `.github/workflows/lab-precision-clip.yml` (Core + Precision Clip en Windows y macOS, pluginval nivel 10, artefactos VST3/AU).
- Compilación local: ver README de cada plugin (CMake ≥ 3.22, C++20).
