# XAZA Transparent Comp 1.4.0 (catálogo 011)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XTc1

Compresor feed-forward de latencia cero pensado para "pegar" mezclas y másteres sin colorear: curva estática exacta con rodilla suave, detector pico↔RMS, release automático dependiente del programa, filtro paso alto en la cadena lateral y modo Mid/Side.

## Botón LEVEL WITHOUT PUMPING
Iguala el nivel sin que se note el bombeo. Pulsa el botón, dale al play y espera 12 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
| Control | Rango | Función |
|---|---|---|
| Threshold | −60…0 dB | Umbral |
| Ratio | 1…20:1 | Relación |
| Knee | 0…24 dB | Ancho de la rodilla suave (cuadrática) |
| Attack | 0,05…200 ms | Constante de ataque (63 %) |
| Release | 5…3000 ms | Constante de release (63 %) |
| Auto Rel | 0…100 % | Release dependiente del programa: la reducción sostenida se recupera lento (5× release); los picos cortos, al ritmo de Release |
| RMS | 0…100 % | Detector: 0 = pico, 100 = RMS (ventana 10 ms) |
| SC HPF | Off, 20…400 Hz | Paso alto de 2.º orden solo en el detector |
| Link | 0…100 % | Enlace estéreo (forzado a 0 en Mid/Side) |
| Stereo | Stereo / Mid-Side | Procesa L/R o M/S |
| Makeup / Auto Makeup | −12…+24 dB | Ganancia de compensación; Auto = −½ de la ganancia estática a 0 dBFS |
| Mix | 0…100 % | Paralelo (seco sin retardo: latencia 0) |
| Delta | on/off | Escucha solo lo que se quita |
| Output | −24…+12 dB | Salida |

Interfaz: curva estática real con punto del detector en vivo, reducción grande e historial, medidores de pico de entrada/salida y GR. 9 presets de fábrica.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Latencia 0 muestras.
- Curva estática: error máximo 0,049 dB frente a la teórica (−60…0 dBFS).
- Ataque/release: constantes medidas = ajustadas (1/10/50 ms; 50/300 ms).
- Auto Rel 100 %: tras 2 s de reducción, recuperación 1153 ms; tras 20 ms, 231 ms (igual que sin él).
- THD 1 kHz a −6 dBFS (umbral −18, ratio 2, ataque 10 / release 150): −73,5 dB detector pico, −117,1 dB detector RMS.
- Por debajo del umbral y la rodilla: salida bit-idéntica a la entrada.
- CPU: 0,46 % @48 kHz, 0,93 % @96 kHz de un núcleo.
- pluginval nivel 10 (con interfaz) OK; ASan/UBSan sin errores.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
