# Compression

## What the controls do
- Threshold/ratio decide how much; gain reduction (GR) is what matters: read xaza_get_meters gain_reduction_max_db.
- Attack: slow (10-30 ms) lets transients through = punch; fast (0.1-3 ms) catches peaks = control, can dull.
- Release: fast = more level/density, can pump/distort lows; slow = smooth, can choke the next hit. Set it to breathe with the tempo; XAZA C1 "autoRelease" adapts.
- Knee: soft for transparent, hard for obvious.
- Sidechain HPF (C1 "scHpf" 60-150 Hz) stops the low end from driving the compressor on buses.
- Mix (parallel): heavy compression blended 20-50 % keeps transients and adds density.

## Character (C1 "character"/"detector"; dedicated: FC1 FET, OC1 opto, BC1 bus VCA, VC1 vari-mu)
- VCA: clean, precise, punchy (drums, bus glue).
- Opto: smooth, programme-dependent (vocals, bass).
- FET: fast, aggressive, colour (vocals in rap/rock, room, drums).
- Valve/vari-mu: slow, thick glue (bus, master).
- Peak detector for control, RMS for level/smoothness. Feed-forward is tighter, feedback smoother.
- Upward compression (C1 "direction") lifts quiet detail without squashing peaks.

## Starting points
| Source | Ratio | Attack | Release | GR |
|---|---|---|---|---|
| Lead vocal | 3-4:1 (or two stages) | 3-10 ms | 40-100 ms / auto | 3-6 dB (+ clip/limit peaks) |
| Kick | 4:1 | 10-30 ms | 50-100 ms | 2-4 dB |
| Snare | 4:1 | 5-20 ms | 60-120 ms | 3-5 dB |
| Bass | 4:1 | 5-20 ms | 80-200 ms | 3-6 dB |
| Drum bus | 2-4:1 | 10-30 ms | auto / tempo | 2-4 dB (or parallel) |
| Mix bus | 1.5-2:1 | 10-30 ms | auto | 1-2 dB |
- Check with measurements: crest factor (xaza_get_spectrum crest_db) dropping a lot = over-compressed. Mix crest about 9-14 dB before mastering is healthy for most modern genres; < 8 dB is very dense.
- Serial light compression beats one heavy compressor.
