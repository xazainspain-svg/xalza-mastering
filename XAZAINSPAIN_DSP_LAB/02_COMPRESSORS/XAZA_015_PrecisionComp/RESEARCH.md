# RESEARCH — XAZA Precision Comp

- Referencia funcional (catálogo 015): compresores de precisión con estilos seleccionables, rango, lookahead, filtros de sidechain con escucha, auto gain y visualización. Solo funciones; no se ha copiado código, aspecto, marca, nombres de estilos ni presets.
- Estilos (ventana del detector, una o dos etapas, release dependiente de la reducción): diseño propio; parámetros de cada estilo = **HIPÓTESIS** de ajuste. Comportamiento **MEDIDO** en TEST_REPORT.md.
- Auto gain = +½ de la reducción estática a 0 dBFS: regla propia (**HIPÓTESIS**), no compensa la sonoridad percibida.
- Curva y rodilla: Core `compressorGainDb` (**MEDIDO**: 0,0000 dB frente a la fórmula).
