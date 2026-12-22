# XAZA True Peak Limiter 1.3.0 (catálogo 045)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XTp1

Limitador de picos con lookahead y techo garantizado en **true peak** (incluye los picos entre muestras), para la última etapa de un máster.

## Botón STREAMING MASTER
Deja el máster a −14 LUFS y −1 dB de pico real para streaming. Pulsa el botón, dale al play y espera 12 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
| Control | Rango | Función |
|---|---|---|
| Input | −12…+24 dB | Ganancia hacia el limitador |
| Ceiling | −12…0 dBTP | Techo de salida en true peak |
| Release | 1…1000 ms | Recuperación tras un pico |
| Adaptive | 0…100 % | Release dependiente del programa: la reducción sostenida se mantiene en su media (menos distorsión en graves); los picos cortos se recuperan al ritmo de Release |
| Lookahead | 0,5…5 ms | Antelación del detector; la latencia del plugin no cambia |
| Link | 0…100 % | Enlace estéreo |
| Oversampling | 1x / 2x / 4x | Etapa principal sobremuestreada; la guarda true peak siempre está activa |
| Delta | on/off | Escucha lo que se quita |
| Gain Match | on/off | Baja la salida en −Input para comparar a igual nivel |

Medidores: pico de entrada, true peak de salida, reducción (actual y máxima), acción de la guarda TP, LUFS a corto plazo (BS.1770). 9 presets de fábrica.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- True peak de salida ≤ techo en todo el conjunto de prueba: peor caso 0,068 dB por debajo del techo (referencia 16x/128 tomas).
- Latencia fija: 551 muestras @48 kHz (11,48 ms); 526 @44,1 kHz; 863 @96 kHz.
- THD con ~1 dB de reducción: −150 dB o menos a 1 kHz, −71,1 dB a 100 Hz.
- Release adaptativo 100 %: THD de un bajo de 55 Hz con ~6 dB de reducción −38,3 dB frente a −29,1 dB sin él.
- CPU @48 kHz: 2,7 % (1x), 2,9 % (2x), 3,7 % (4x) de un núcleo.
- pluginval nivel 10 (con interfaz) OK.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
