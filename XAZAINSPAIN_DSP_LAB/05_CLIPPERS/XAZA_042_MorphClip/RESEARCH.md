# Investigación
- Función de referencia (catálogo 042): saturador/clipper con un control continuo entre curva suave y dura. Solo la función; implementación propia.
- Se descartó la familia t/(1+|t|^p)^(1/p): su antiderivada no es cerrada y una tabla con error 1e-8 se amplifica en el cociente de ADAA (umbral 1e-5) hasta ~1e-3. La mezcla tanh/duro tiene antiderivada exacta.
- Morph mezcla curvas, no mueve un codo: con h > 0 la derivada tiene un salto en |t| = c (por eso H9 sube con Morph, MEDIDO).
- Valores de los presets = HIPÓTESIS de ajuste.
