# XAZA Band Enhancer 1.4.0 (catálogo 038)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XBe1

Realzador armónico por bandas: hasta cinco bandas extraen su contenido con un pasa-banda (dos RBJ iguales en serie, 0 dB en el centro, faldas de 12 dB/oct), lo saturan por separado y lo suman a la señal con su propia cantidad. Solo se satura lo que hay en cada banda, así que un grave fuerte no ensucia los agudos. Sobremuestreo 4x (2x a 88,2 kHz o más) con ADAA. Diseño propio, inspiración solo funcional (catálogo 038): no se copia código, aspecto, marca ni presets de ningún producto.

## Botón WAKE THE DULL BANDS
Despierta solo las bandas apagadas. Pulsa el botón, dale al play y espera 8 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Freq 1–5** 20 Hz–20 kHz (por defecto 80 / 250 / 1k / 4k / 12k). **Amount 1–5** −6…+12 dB (0 dB = banda apagada; negativo resta la banda).
- **Width** Q 0,3–4 común a las bandas. **Drive** 0–24 dB (no cambia el nivel en pequeña señal). **Mode** Clean (lineal, EQ paralelo), Soft (impares), Warm (asimétrica, pares + impares), Rectify (pares fuertes).
- **Mix** 0–100 % sobre la entrada alineada. **Output** ±12 dB. Bypass con fundido y latencia compensada. 8 presets.
- Pantalla: curva del modo con drive y respuesta en pequeña señal (fórmula exacta del motor) con los centros de banda.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Todas las cantidades a 0 dB o Mix 0: salida = entrada retrasada 63 muestras @48 kHz, bit a bit.
- Respuesta a −80 dBFS = 1 + Σ(G−1)·BP² en los cuatro modos, ≤ 0,0060 dB.
- Selectividad: banda 100 Hz +12 dB drive +24 → H3 de 100 Hz −18,0 dBc y IMD sobre un tono de 5 kHz −89,1 dBc.
- Soft: H2 −235,5 dBc (solo impares); Rectify: H2 −12,9 dBc.
- Alias 15 kHz −6 dBFS (banda 15 kHz +12 dB): drive +12 −106,4 dBc; +24 −68,9 dBc (se informa, K-022).
- Bloques de cualquier tamaño: salida idéntica. CPU 13,1 % de un núcleo @48 kHz con las cinco bandas activas. ASan/UBSan limpio. pluginval nivel 10: ver TEST_REPORT.md.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
