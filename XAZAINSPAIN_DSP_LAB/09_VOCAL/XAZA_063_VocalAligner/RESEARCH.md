# Investigación
- Función de referencia (catálogo 063): alinear el timing de un doblaje con una guía. Solo la función; implementación propia (DTW + WSOLA, técnicas públicas).
- Sin ARA ni almacenamiento de audio: solo se guardan los rasgos (16 bandas) y el doblaje se procesa en directo con latencia fija (HIPÓTESIS de diseño: el host reproduce la misma pista del doblaje).
- Rasgos, penalización DTW, umbral de silencio y suavizado por defecto (20 ms) = HIPÓTESIS de ajuste; 20 ms elegido entre 10/20/40/60 ms con la prueba sintética (MEDIDO).
