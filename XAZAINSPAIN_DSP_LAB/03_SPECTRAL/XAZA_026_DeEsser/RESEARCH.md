# Investigación
- De-essing por detector de banda y reducción dinámica (banda o banda ancha): técnica pública documentada en manuales de procesadores de dinámica (INFERIDO); implementación propia, derivada del DE-ESS de la colección XAZA (auditoría 22cf5c6: banda −24 dB a 6,5 kHz).
- De-essers del mercado: referencia funcional (detección relativa/absoluta, banda/ancho, lookahead, listen). Sin código, aspecto ni presets de terceros.
- Medido en desarrollo: un arranque brusco de señal (sin fundido) dispara la detección relativa unos pocos ms (−2,7 dB en 5 muestras): es contenido de banda ancha real, no un fallo; las pruebas usan un fundido de 10 ms.
- Medido: el Shelf de primer orden con esquina en Frequency recortaba solo −2,45 dB la sibilancia de 6–9 kHz; con la esquina en Frequency/2, −3,89 dB y la voz −0,024 dB.
