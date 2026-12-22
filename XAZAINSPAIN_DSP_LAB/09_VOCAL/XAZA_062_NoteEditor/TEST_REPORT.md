# Test report — XAZA Note Editor 1.0.0

Linux x64, GCC, Release. Fecha 2026-12-22. Todo MEDIDO con voz sintética y medidor de periodo independiente.

Criterios: 3 notas detectadas con centros ±0,05 st y corte de legato ±3 marcos; Pitch Centre 100 % = semitono exacto; Pitch Drift 100 % deja < 0,08 st de deriva y > 0,12 st de vibrato; re-detección conserva el tono final; grabación < −80 dB y reproducción sin editar < −60 dB respecto a la entrada retardada; notas editadas a ±0,05 st del objetivo; bloques 480/240 < 1e-5; pista guardada/restaurada.

## Tests (Catch2)
```
segmentation: 3 notes: [5-55 59.97] [55-95 61.98] [113-143 64.30]
centre 100 %: 64.413 -> 64.000; drift 100 %: wander 0.280 -> 0.006 st, vibrato kept 0.284 st; moved +2: 66.17; carried shift 2.00
capture pass vs delayed input -300.0 dB; unedited pass -300.0 dB; edited: note 1 centre 69.016 (target 69), note 2 centre 73.795 (target 73.808)
blocks 480 vs 240 (host position given per block) max diff 4.82e-06
===============================================================================
All tests passed (19 assertions in 4 test cases)
```

## ASan + UBSan (Debug -O1)
All tests passed (19 assertions in 4 test cases). Sin errores de AddressSanitizer ni UBSan.

## Benchmark (Benchmarks/results/bench.csv)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
playback_edited,44100,351.6,1.551
playback_edited,48000,402.7,1.933
playback_edited,96000,298.7,2.868
playback_edited,192000,357.9,6.871
```

## pluginval
VST3, --strictness-level 10: 3/3 en serie y 4/4 en paralelo SUCCESS.

## Pendiente
- Prueba en DAW Windows/macOS del usuario con una toma real (NO VERIFICADO).
