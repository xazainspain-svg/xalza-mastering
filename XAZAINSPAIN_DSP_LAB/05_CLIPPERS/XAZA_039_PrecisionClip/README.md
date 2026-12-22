# XAZA PRECISION CLIP

**XAZAINSPAIN AUDIO TECHNOLOGIES · catálogo 039 · v1.0.0**

Clipper de mastering original: 5 curvas, sobremuestreo FIR de fase lineal hasta 16x con ADAA, guardián de true peak,
monitorización delta, gain match, L/R o M/S, latencia constante y compensada.

![Interfaz](Documentation/interface.png)

## Botón SHAVE THE PEAKS
Recorta tanto pico como se puede antes de que se oiga. Pulsa el botón, dale al play y espera 6 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Parámetros
| Parámetro | Rango | Notas |
|---|---|---|
| Input | −12 … +24 dB | drive hacia el clipper |
| Ceiling | −12 … 0 dBFS | nivel de recorte y techo del guardián |
| Curve | Hard, Knee, Cubic, Tanh, Sigmoid | ver ALGORITHM.md |
| Knee | 0 … 100 % | ancho de la rodilla (curva Knee) |
| Asymmetry | 0 … 100 % | semiciclo negativo más suave → armónicos pares, sin CC |
| Oversampling | 1x, 2x, 4x, 8x, 16x | la latencia no cambia |
| ADAA | on/off | activo desde 2x |
| Output | −24 … +12 dB | |
| Mix | 0 … 100 % | paralelo, seco alineado en latencia |
| Delta | on/off | escucha lo que el clipper añade/quita |
| Gain Match | on/off | salida −Input: comparar a igual nivel |
| Stereo | L/R, M/S | |
| TP Guard | on/off | garantiza el techo en true peak (≤ techo medido) |
| Bypass | | compensado en latencia, fundido de 20 ms |

## Compilar
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release            # descarga JUCE 9.0.7 y Catch2 3.7.1
cmake --build build --config Release
ctest --test-dir build -C Release                          # pruebas del motor
```
Windows 11: Visual Studio 2022 Build Tools + CMake ≥ 3.22 (mismo comando; el VST3 queda en
`build/XazaPrecisionClip_artefacts/Release/VST3/`). Opciones: `-DXAZA_JUCE_PATH=<JUCE local>`, `-DXAZA_CLIP_BUILD_PLUGIN=OFF`.

## Medir
```bash
python3 ../../11_TEST_SIGNALS/gen_signals.py /tmp/xaza-signals 48000
python3 Benchmarks/measure.py build/clip_render /tmp/xaza-signals Benchmarks/results
build/clip_bench > Benchmarks/results/cpu_benchmark.csv
```

Documentos: RESEARCH.md · ALGORITHM.md · IMPROVEMENTS.md · TEST_REPORT.md · CHANGELOG.md · THIRD_PARTY_NOTICES.md
