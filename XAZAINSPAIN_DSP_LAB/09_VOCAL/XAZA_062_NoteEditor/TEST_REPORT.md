# Test report — XAZA Note Editor 2.0.0

Linux x64, GCC, Release. Fecha 2026-12-22. Todo MEDIDO.

## Tests (Catch2)
```
segmentation: 3 notes: [5-55 59.97] [55-95 61.98] [113-143 64.30]
centre 100 %: 64.413 -> 64.000; drift 100 %: wander 0.280 -> 0.006 st, vibrato kept 0.284 st; moved +2: 66.17; carried shift 2.00
capture pass vs delayed input -300.0 dB; unedited pass -300.0 dB; edited: note 1 centre 69.019 (target 69), note 2 centre 73.795 (target 73.811)
blocks 480 vs 240 (host position given per block) max diff 0
sung melody: 6 notes of 6: [0.21-0.92 56.97] [0.92-1.28 58.93] [1.28-1.63 59.97] [1.81-2.83 52.07] [2.91-3.12 54.91] [3.12-3.93 57.43]
moved +4 / -5 st with the vibrato removed: worst deviation from the first to the last period 5.6 ct, level +0.01 / -0.03 dB
second pass of a loop vs the first: max difference 0.011
===============================================================================
All tests passed (53 assertions in 8 test cases)
```

## Voz real (una voz masculina, 24 s, medidor de tono independiente)
- Segmentación: 1.2.0, 139 notas, 31 con centro a > 1 st; 2.0, 55 notas, 3 con centro a > 1 st.
- FIX TAKE (plugin completo, La mayor detectada): error mediano por nota 39,4 → 8,9 ct; a menos de 20 ct, 11 → 38 de 50 notas. 23 de 53 notas quedan marcadas para revisar.
- Guardar y restaurar el estado, deshacer/rehacer y exportar MIDI (una nota por nota detectada): correcto.

## ASan + UBSan
8 casos, 53 comprobaciones, sin errores.

## Benchmark
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
playback_edited,44100,344.4,1.519
playback_edited,48000,358.0,1.719
playback_edited,96000,294.0,2.823
playback_edited,192000,325.9,6.258
```

## pluginval
VST3 Linux, --strictness-level 10, en serie con interfaz: 3/3 SUCCESS.

## Pendiente
- Prueba en el DAW del usuario, incluido arrastrar el MIDI (NO VERIFICADO).
