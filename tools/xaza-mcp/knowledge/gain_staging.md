# Gain staging

- Float DAWs do not clip internally, but plugins (saturation, compressors, analog-modelled curves) have sweet spots: feed them about -18 dBFS RMS / -12..-6 dBFS peaks.
- Track targets: peaks -10..-6 dBFS, RMS about -18..-20 dBFS. Lower the clip/input gain, not the fader, if a source is too hot.
- Mix bus: peaks <= -6 dBFS, integrated about -20..-16 LUFS, true peak well below 0. This leaves the mastering engineer (or XAZA LX1/MC1) room to work.
- XAZA auto-gain compensates only the level its own process adds/removes; input changes still pass. Use the plugin's output/gain to set level, not to "make it sound better".
- After compression and saturation re-check levels: compare at matched loudness (xaza_try_settings reports LUFS deltas).
- Low end eats headroom: if the bus peaks are high but it does not sound loud, check sub energy (xaza_get_spectrum, regions sub/bass).
