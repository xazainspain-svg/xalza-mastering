# Investigación
- Función de referencia (catálogo 043): clipper con varios modos, incluido el recorte por bandas, y control de techo final. Solo la función; implementación propia.
- Reparto a la tasa sobremuestreada: un solo sobremuestreador para las tres bandas (en vez de tres) y los filtros LR4 no sufren la deformación bilineal cerca de Nyquist.
- Dos recortes en cascada (banda + final) generan más alias que uno: −97,2 frente a −79,3 dBc (MEDIDO). El recorte final sigue activo por defecto porque la suma de bandas puede superar el techo (+8,87 dBFS en la prueba de tres tonos, MEDIDO).
- Valores de los presets = HIPÓTESIS de ajuste.
