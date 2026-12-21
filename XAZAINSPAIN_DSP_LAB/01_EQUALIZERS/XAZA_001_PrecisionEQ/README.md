# XAZA PRECISION EQ

**XAZAINSPAIN AUDIO TECHNOLOGIES · catálogo 001 · v1.1.0**

Ecualizador paramétrico de mastering original: hasta 24 bandas creadas a demanda, cada una estática o dinámica, fase mínima y latencia cero, diseños "matched" al
prototipo analógico (sin el estrechamiento de agudos cerca de Nyquist de los diseños bilineales), ruteo por banda
estéreo / mid / side / izquierda / derecha, automatización sin clics y curva en pantalla = respuesta real.

![Interfaz](Documentation/interface.png)

## Parámetros (por banda ×24)
| Parámetro | Rango | Notas |
|---|---|---|
| On | on/off | doble clic en el nodo también lo cambia |
| Type | Bell, Low Shelf, High Shelf, Low Cut, High Cut, Notch, Tilt | |
| Frequency | 10 Hz … 30 kHz (log) | limitado a 0,49·fs internamente |
| Gain | −30 … +30 dB | Bell, shelves, Tilt (Tilt: ganancia total de extremo a extremo) |
| Q | 0,1 … 40 (log) | Bell, shelves, Notch; en cortes solo con 12 dB/oct (resonancia) |
| Slope | 6, 12, 18, 24, 36, 48, 72, 96 dB/oct | cortes Butterworth |
| Route | Stereo, Mid, Side, Left, Right | |
| Dynamic | on/off | Bell, shelves y Tilt: la ganancia se mueve según la señal de la propia banda |
| Threshold | −60 … 0 dB | nivel (pico de un seno) de la señal filtrada de la banda |
| Ratio | 1:1 … 20:1 | rodilla suave de 6 dB |
| Attack / Release | 0,1–200 ms / 5–2000 ms | |
| Range | −24 … +24 dB | negativo = recorta al superar el umbral; positivo = realza |

Globales: **Output** (−24 … +24 dB), **Auto Gain** (compensación estática de sonoridad K-ponderada, ver ALGORITHM.md),
**Bypass** (fundido de 20 ms; latencia 0). Interfaz: doble clic en vacío crea una banda y sobre un nodo la borra, clic derecho = menú de banda, nodos arrastrables (frecuencia/ganancia), rueda = Q, curva dinámica en vivo (blanca),
analizador FFT post-EQ, curva del camino side/derecho cuando se usan, ventana escalable 60–200 %, 9 presets de fábrica.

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
Pendiente: prueba en DAW (REAPER/FL Studio), modo de fase lineal y modo espectral tipo supresor de resonancias (ver IMPROVEMENTS.md).

¿Por qué 24 y no "ilimitadas"? Los hosts VST3/AU necesitan un número fijo de parámetros automatizables; 24 bandas creadas a demanda es el mismo criterio que usan los EQ de referencia del mercado (RESEARCH.md).
