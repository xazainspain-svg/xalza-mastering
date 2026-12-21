# Investigación
- D. Giannoulis, M. Massberg, J. D. Reiss, "Digital Dynamic Range Compressor Design—A Tutorial and Analysis", JAES 60(6), 2012 — curva con rodilla suave y detectores "smooth branching" en dominio log (CONFIRMADO: fórmulas aplicadas tal cual en el Core).
- U. Zölzer, *DAFX* (2.ª ed.), cap. 4 — detector RMS / pico y constantes de tiempo.
- Release dependiente del programa: concepto conocido de compresores de bus clásicos (doble constante de tiempo). Implementación propia con dos suavizadores en dB; no copia ningún circuito ni código (INFERIDO a partir de descripciones públicas del comportamiento, no de esquemas).
- SC HPF: práctica habitual en compresión de bus para que el grave no dispare la reducción (MEDIDO aquí: 40 Hz a −6 dBFS, GR −17,34 dB sin filtro, −0,02 dB con HPF 200 Hz).

Inspiración funcional solamente (compresores de bus y de mastering transparentes en general); sin código, recursos, nombres ni presets de terceros.
