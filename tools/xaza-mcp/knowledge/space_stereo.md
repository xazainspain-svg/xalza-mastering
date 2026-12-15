# Space, depth and stereo

- Reverb/delay: XAZA RV1 (reverb) and DL1 (delay) on send/return tracks with mix=100 (the user creates the sends in the DAW; you set the plugins). Without them, advise settings for the DAW's own.
- Depth: front = dry, bright, transient; back = darker, more reverb, less transient, lower level.
- RV1 "duck" and DL1 "duck" keep the vocal clear while it sings. Reverb basics: pre-delay 10-40 ms keeps vocals in front; HPF the return 150-300 Hz and LPF 6-10 kHz to avoid mud and sizzle; short rooms for drums, plates for vocals/snare, halls for pads. Sync decays to tempo.
- Delay: 1/8 or 1/4 dotted throws on vocal phrase ends; filter the returns; ping-pong for width.
- Width (XAZA SI3): widen mids/highs, keep low end mono ("monoBelow" 100-150 Hz). Check mono: correlation should stay > 0; a widener that drops the mono level of the hook > 1-2 dB is too much.
- Stereo corrector (SC1): fixes out-of-phase content and L/R imbalance.
- Measure: xaza_get_spectrum side_db per band (side in the sub region should be at least 15-20 dB under total), correlation.
