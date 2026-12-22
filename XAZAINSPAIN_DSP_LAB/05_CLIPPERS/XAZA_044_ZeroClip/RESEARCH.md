# Investigación
- Función de referencia (catálogo 044): clipper gratuito de latencia cero con varias curvas y comparación a igual nivel. Solo la función; implementación propia.
- Se probó ADAA de 1.er orden a tasa base sin sobremuestreo (descartado, MEDIDO): sobre la señal completa promedia media muestra (−6 dB a 16 kHz @48k); aplicado solo al residuo, los picos pasaban de −6 a +13,8 dBFS con +18 dB de entrada; aplicado solo cerca del techo, el salto de tiempo al entrar empeoraba el alias a 5 kHz (−20 frente a −32 dBc).
- Por eso: Off = recorte exacto, y semibandas IIR de fase mínima como alternativa de pocas muestras de latencia (a diferencia de los FIR de fase lineal de 039–043, 63 muestras).
- Valores de los presets = HIPÓTESIS de ajuste.
