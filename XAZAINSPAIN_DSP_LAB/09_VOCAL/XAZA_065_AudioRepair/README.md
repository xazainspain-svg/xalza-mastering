# XAZA Audio Repair 1.4.0 (catálogo 065)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XRp1

Restauración en tiempo real en una cadena de latencia fija: **de-clip**, **de-click**, **de-hum** y **de-noise** (perfil aprendido o adaptativo). Diseño propio; inspiración solo funcional (catálogo 065): no se copia código, aspecto, marca ni presets de ningún producto.

## Botón DIAGNOSE THE RECORDING
Diagnostica la grabación (saturación, clics, zumbido, ruido) y activa solo lo necesario. Pulsa el botón, dale al play y espera 10 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Uso
- Activar cada módulo con su botón. Con todo apagado la salida es la entrada retardada exacta.
- De-noise **Learned**: reproducir un tramo con solo ruido con **LEARN** activado, desactivarlo y procesar. El perfil se guarda con la sesión (CLEAR PROFILE lo borra). **Adaptive**: sigue el suelo de ruido sin aprender.
- **LISTEN REMOVED**: escucha solo lo que se quita (entrada − salida).

## Controles
- De-clip: **Clip Level** (nivel al que recortó la grabación). De-click: **Sensitivity**. De-hum: 50/60 Hz y nº de armónicos (1–8). De-noise: **Reduction** (atenuación máx.), **Threshold** (desplaza la estimación de ruido), modo Learned/Adaptive.
- Output, bypass con latencia compensada. 8 presets (Vinyl Clean, Hum 50/60 Hz, Dialogue Hiss, Room Tone Adaptive, Clipped Recording, Full Restore…).

## Resultados (MEDIDO, Linux x64, señales sintéticas; detalle en TEST_REPORT.md)
- De-click: 30 clics (1–8 muestras, hasta ±0,6) → error frente a la señal limpia −22,9 → −53,4 dB; señal limpia: 0 reparaciones, salida idéntica.
- De-clip (recorte 1,9 dB bajo el pico): error −39,4 → −59,9 dB.
- De-hum 50 Hz ×6: zumbido −37 dB o más; tonos del programa cambian ≤ 0,02 dB.
- De-noise aprendido (ruido −40 dBFS, Reduction 20): suelo −40 → −58,5 dBFS; tonos ≤ 0,05 dB.
- De-noise adaptativo: suelo −40 → −51 dBFS; con acorde denso y estable (peor caso) la mejora durante la música es pequeña (error −18,3 → −20,3 dB) y los tonos cambian hasta 0,99 dB.
- Latencia fija 4736 muestras @48 kHz (98,7 ms). CPU ≈ 4,3 % de un núcleo @48 kHz con todo activo (estéreo).

## Limitaciones
- Clics de hasta 48 muestras; de-clip para tramos ≥ 2 muestras de hasta 64 muestras.
- El modo adaptativo no distingue bien ruido de música muy densa y estacionaria: para ruido constante usar Learned.
- Probado con señales sintéticas (NO VERIFICADO con grabaciones reales).

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
