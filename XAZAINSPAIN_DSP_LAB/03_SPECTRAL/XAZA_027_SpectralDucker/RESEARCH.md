# Investigación
- Ducking espectral (ecualización dinámica de la principal controlada por el espectro del sidechain): técnica pública de mezcla (sidechain por bandas, INFERIDO de la literatura general); implementación propia sobre el marco STFT de 021/022.
- Herramientas de ducking espectral del mercado: referencia funcional (corte por bandas guiado por sidechain, amount, ataque/release). Sin código, aspecto ni presets de terceros.
- Medido en desarrollo: suavizar el corte con una media triangular reducía a la mitad la profundidad de un tono aislado (−5,6 dB en lugar de −10,3); se cambió a un núcleo de máximo (mantiene la profundidad, extiende el ancho).
- Medido: un error de la prueba leía la salida fuera del búfer (valores +541 dB); corregido, no era un fallo del motor.
