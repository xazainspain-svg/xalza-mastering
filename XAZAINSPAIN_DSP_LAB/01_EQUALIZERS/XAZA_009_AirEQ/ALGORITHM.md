# ALGORITHM — XAZA Air EQ

- Seis secciones en serie, estéreo enlazado, latencia 0.
- Bandas: campanas de magnitud ajustada (Core `MatchedFilter`, Q 0,6) en 10 / 40 / 160 / 650 / 2500 Hz. El corte usa el inverso exacto del realce (ceros ↔ polos), así +g y −g se anulan.
- Air: prototipo analógico H(s) = (√G·s + 1)/(s/√G + 1), s normalizada a la frecuencia Air (allí la ganancia es √G, la mitad en dB). Sección digital de 1.er orden ajustada en tres puntos: DC, Nyquist y la frecuencia donde el prototipo alcanza la mitad (en dB) de su valor en Nyquist. Los tres puntos dan una ecuación de 2.º grado palindrómica en el polo; se toma la raíz estable. Numerador de fase mínima a partir de |b0+b1| y |b0−b1|.
- Valores (ganancias y frecuencia Air) se deslizan 20 ms (frecuencia en dominio logarítmico); coeficientes cada 32 muestras. Sección a 0: fuera del cálculo.
