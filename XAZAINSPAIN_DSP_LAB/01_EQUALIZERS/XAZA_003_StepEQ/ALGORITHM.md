# ALGORITHM — XAZA Step EQ

- Cada control guarda un índice de paso (frecuencias, Q, formas) o una ganancia múltiplo de 0,5 dB (`snapGain`), así el recall es exacto.
- Secciones (orden): HPF, Low Shelf, Low, Mid, High, High Shelf, LPF. Prototipos analógicos con ajuste de magnitud (Core `MatchedFilter`, Vicanek 2016); bilineal si el ajuste falla. Campana de corte = inversa exacta de la de realce. HPF/LPF Butterworth de 2.º orden (Q 0,707).
- Una sección con ganancia 0 (o un filtro Off) no se procesa: paso exacto.
- Q proporcional: Q_eff = Q · (1 + |g| / 12) (ley propia: a +12 dB la campana es el doble de estrecha).
- Canales: Linked (A en L y R), Dual (A = L, B = R), Mid/Side (M = (L+R)/2 con A, S = (L−R)/2 con B, L = M+S, R = M−S). Si todo es plano no se hace la ida y vuelta M/S (bit a bit).
- Cambios de paso suavizados en 20 ms (frecuencia y Q en escala logarítmica, ganancia lineal), rediseño cada 32 muestras; filtros Off ↔ On inmediatos (estado a cero). Latencia 0.
