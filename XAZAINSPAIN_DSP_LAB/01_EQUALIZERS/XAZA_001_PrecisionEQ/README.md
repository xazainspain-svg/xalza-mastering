# XAZA PRECISION EQ

**XAZAINSPAIN AUDIO TECHNOLOGIES · catálogo 001 · v1.6.0**

Ecualizador paramétrico de mastering original: hasta 24 bandas creadas a demanda, cada una estática, dinámica o de supresión de resonancias (modo espectral), fase mínima y latencia cero (salvo el modo Resonance, ~21 ms), con seguimiento de armónicos (las bandas siguen el tono detectado), diseños "matched" al
prototipo analógico (sin el estrechamiento de agudos cerca de Nyquist de los diseños bilineales), ruteo por banda
estéreo / mid / side / izquierda / derecha, automatización sin clics y curva en pantalla = respuesta real.

![Interfaz](Documentation/interface.png)

## Botón FIND THE PROBLEMS
Encuentra las resonancias que molestan y las corta con la profundidad justa. Pulsa el botón, dale al play y espera 8 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Parámetros (por banda ×24)
| Parámetro | Rango | Notas |
|---|---|---|
| On | on/off | doble clic en el nodo también lo cambia |
| Type | Bell, Low Shelf, High Shelf, Low Cut, High Cut, Notch, Tilt | |
| Frequency | 10 Hz … 40 kHz (log) | limitado a 0,49·fs internamente |
| Gain | −30 … +30 dB | Bell, shelves, Tilt (Tilt: ganancia total de extremo a extremo) |
| Q | 0,1 … 40 (log) | Bell, shelves, Notch; en cortes solo con 12 dB/oct (resonancia) |
| Slope | 6, 12, 18, 24, 36, 48, 72, 96 dB/oct | cortes Butterworth |
| Route | Stereo, Mid, Side, Left, Right | |
| Dynamic | on/off | Bell, shelves y Tilt: la ganancia se mueve según la señal de la propia banda |
| Threshold | −60 … 0 dB | nivel (pico de un seno) de la señal filtrada de la banda |
| Ratio | 1:1 … 20:1 | rodilla suave de 6 dB |
| Attack / Release | 0,1–200 ms / 5–2000 ms | |
| Range | −24 … +24 dB | negativo = recorta al superar el umbral; positivo = realza. En modo Resonance: profundidad máxima = |Range| |
| Resonance | on/off | la banda no filtra: reduce picos estables que sobresalen de la envolvente espectral en su región (ALGORITHM.md §3b) |
| Sensitivity | 0 … 24 dB | cuánto debe sobresalir un pico de la envolvente local para reducirse (menos = más acción) |
| Envelope Width | 0,25 … 4 oct | ancho de la envolvente de referencia (más ancho = detecta picos más anchos) |
| Track Pitch | on/off | la frecuencia sigue al tono detectado en la entrada (40–1500 Hz) × Harmonic; sin tono se mantiene la última |
| Harmonic | 1 … 16 | múltiplo del tono fundamental (1 = f0) |

Globales: **Output** (−24 … +24 dB), **Auto Gain** (compensación estática de sonoridad K-ponderada, ver ALGORITHM.md),
**Bypass** (fundido de 20 ms; seco retrasado la latencia vigente). Interfaz: doble clic en vacío crea una banda y sobre un nodo la borra, clic derecho = menú de banda, nodos arrastrables (frecuencia/ganancia), rueda = Q, curva dinámica en vivo (blanca), reducción de resonancias en vivo (roja),
analizador FFT post-EQ, curva del camino side/derecho cuando se usan, ventana escalable 60–200 %, lectura del tono detectado, 13 presets de fábrica.

![Modo Resonance medido](Documentation/resonance_demo.png)

## Compilar
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release            # descarga JUCE 9.0.7 y Catch2 3.7.1
cmake --build build --config Release
ctest --test-dir build -C Release                          # pruebas del motor
```
Windows 11: Visual Studio 2022 Build Tools + CMake ≥ 3.22 (mismo comando; VST3 en
`build/XazaPrecisionEQ_artefacts/Release/VST3/`). Opciones: `-DXAZA_JUCE_PATH=<JUCE local>`, `-DXAZA_EQ_BUILD_PLUGIN=OFF`.

## Medir
```bash
python3 Benchmarks/measure.py build/eq_response Benchmarks/results   # respuesta vs analógico vs bilineal
build/eq_bench > Benchmarks/results/cpu_benchmark.csv
XAZA_REPORT=1 build/xaza_eq_tests                                     # imprime las cifras de cada prueba
```

## Estado
Linux x64: pruebas, sanitizers y pluginval nivel 10 OK. Windows/macOS: CI (`.github/workflows/lab-precision-eq.yml`).
Pendiente: prueba en DAW (REAPER/FL Studio) y modo de fase lineal (ver IMPROVEMENTS.md).

¿Por qué 24 y no "ilimitadas"? Los hosts VST3/AU necesitan un número fijo de parámetros automatizables; 24 bandas creadas a demanda es el mismo criterio que usan los EQ de referencia del mercado (RESEARCH.md).
