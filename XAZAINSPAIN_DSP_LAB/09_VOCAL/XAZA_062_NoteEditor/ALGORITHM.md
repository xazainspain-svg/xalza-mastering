# Algoritmo — XAZA Note Editor 2.0
- **Motor**: `00_CORE/include/xazadsp/VoiceTuning.h`, común con 061; `TakeEngine` le da el desplazamiento de cada marco (`EditSource`). Sin ediciones la salida es la entrada retardada.
- **Captura**: el tono se escribe en una pista de 100 marcos/s con el tiempo exacto del host (inicio, bucle y saltos incluidos).
- **Segmentación** (NoteModel.h): por tramo con tono, camino de mínimo coste que elige centros de nota constantes con un coste por cambio y un tope por marco; el vibrato y los portamentos no parten la nota. Notas < 60 ms se unen o descartan.
- **Ediciones**: centro final = donde la puso el usuario, o centro + c·(nota de la escala − centro). Dentro de la nota: deriva (media de 250 ms) y vibrato (el resto) por separado. Las notas que se tocan se enlazan con un deslizamiento corto.
- **Tonalidad**: duración de las notas contra perfiles de Krumhansl.
- **Nota dudosa**: ≥ 0,1 s y (> 0,25 st fuera tras corregir, > 0,5 st de la nota elegida, o casi a la misma distancia de dos notas de la escala).
- **MIDI**: notas finales al tempo del host, archivo de tipo 0.
