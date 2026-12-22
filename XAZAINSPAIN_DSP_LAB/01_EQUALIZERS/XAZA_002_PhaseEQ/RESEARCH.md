# RESEARCH — XAZA Phase EQ

- Referencia funcional (catálogo 002): EQ de mastering flexible con varios modos de fase y formas de filtro. Solo funciones; no se ha copiado código, aspecto, marca, nombres de modos ni presets.
- Fase lineal por muestreo en frecuencia de la magnitud + retardo N/2: método de diseño estándar de filtros FIR (literatura pública de DSP). **CONFIRMADO** por medida: fase = retardo puro, 0,0000 rad.
- Modo Mixed como fracción de la fase mínima (φ = Blend · φ_min): diseño propio. **MEDIDO**: error ≤ 0,003 rad desde 200 Hz; el pre-eco baja de −3,03 dB (lineal) a −44,61 dB (Blend 100 %).
- Convolución por particiones uniformes (overlap-save): técnica estándar publicada. **MEDIDO**: neutro 1,5·10⁻⁸.
- Filtros de magnitud ajustada: M. Vicanek, "Matched Second Order Digital Filters" (2016), ya en el Core.
- Valores de los presets: **HIPÓTESIS** de ajuste.
