# XazaDSP Core 1.0.0

Biblioteca DSP compartida de XAZAINSPAIN AUDIO TECHNOLOGIES. C++20, solo cabeceras, **sin dependencias** (ni JUCE):
cada plugin la incluye y funciona de forma independiente.

```cmake
add_subdirectory(<lab>/00_CORE)
target_link_libraries(mi_plugin PRIVATE xazadsp::core)
```
```cpp
#include <xazadsp/XazaDSP.h>
```

| Módulo | Contenido |
|---|---|
| `Common.h` | dB, `ScopedNoDenormals` (FTZ/DAZ), `sanitize`, `dot` (SIMD con orden fijo), Bessel I0 |
| `Smoothing.h` | rampas lineales exactas, rampas en dB, suavizado de un polo |
| `MatchedFilter.h` | diseños "matched" al prototipo analógico (sin cramping cerca de Nyquist), latencia cero |
| `Biquad.h` | diseño bilineal (paso bajo/alto/banda, notch, allpass, campana, estanterías, tilt, 1.er orden), TDF-II en double, respuesta en frecuencia, `DcBlocker` |
| `Fft.h` | FFT radix-2 (compleja y real), ventanas Hann, Blackman-Harris, Kaiser (+ beta de Kaiser) |
| `Stft.h` | STFT/WOLA en streaming con reconstrucción perfecta (latencia = N) |
| `Fir.h` | FIR de fase lineal (Kaiser), paso alto por inversión, **fase mínima** (cepstro), filtro FIR |
| `Oversampler.h` | sobremuestreo polifásico de fase lineal 1–16x, latencia entera, compensación de retardo intermedio |
| `Waveshaper.h` | 6 curvas con antiderivada cerrada, **ADAA** de 1.er orden con ecualizador de caída |
| `Dynamics.h` | envolventes pico/RMS/híbrida, línea de retardo, mínimo móvil O(1), **limitador lookahead sin overshoot**, curva de compresor con rodilla |
| `Metering.h` | **BS.1770-4/EBU R128** (momentáneo, short-term, integrado con puertas, LRA), **true peak**, correlación, factor de cresta, gain matching |
| `MultiBand.h` | Mid/Side, crossover Linkwitz-Riley 4.º orden, divisor de N bandas con compensación de fase |
| `Analysis.h` | detector de transitorios, detector de resonancias, escalas psicoacústicas (Bark, ERB, umbral de audición, dispersión) |
| `VoiceTuning.h` | tono de voz: detector NSDF con camino de mínimo coste, tonalidad, afinado, transposición con formantes, voces de armonía (se incluye aparte; 061 y 062) |
| `Presets.h` | formato de preset de texto versionado, independiente del host |

Pruebas: `cmake -S 00_CORE -B build && cmake --build build && build/xazadsp_core_tests` → ver TEST_REPORT.md.
