# 14_BUILD_SYSTEM
- `package.py` — ZIP por plugin y ZIP maestro con MANIFEST.json (SHA-256, versión, estado de validación). Solo incluye archivos versionados en git y binarios reales pasados con `--binary`.
- CI: `.github/workflows/lab-precision-clip.yml` (Core + Precision Clip en Windows y macOS, pluginval nivel 10, artefactos VST3/AU).
- Compilación local: ver README de cada plugin (CMake ≥ 3.22, C++20).
- `assist_tests/` — pasa cada asistente (`GUI/Assistant.h`) por el procesador real sin host: `cmake -S assist_tests -B build -DXAZA_JUCE_PATH=<JUCE>`; `assist_045` (caso con respuesta conocida), `assist_045 all` (nueve materiales), `assist_045 press` (botón real en el editor), `assist_045 toma.wav` (audio propio), `SHOT=foto.png assist_045` (imagen de la ventana).
