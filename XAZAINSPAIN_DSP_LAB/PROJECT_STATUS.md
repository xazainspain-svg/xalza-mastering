# Project status — 2026-12-22

| Module | Version | State | Evidence |
|---|---|---|---|
| 000 XazaDSP Core | 1.1.0 | Implemented | `00_CORE/tests` 19 cases pass (Linux GCC), ASan/UBSan clean |
| 039 XAZA Precision Clip | 1.0.0 | Implemented, Linux-validated | 9 engine tests pass; pluginval 1.0.4 strictness 10 pass (44.1/48/96 kHz, GUI under Xvfb); `Benchmarks/results/` |
| 001 XAZA Precision EQ | 1.6.0 | Implemented (24 bands, 10 Hz-40 kHz, fixed band panel, dynamic + resonance modes, harmonic tracking), Linux-validated | 20 engine tests pass; pluginval 1.0.4 strictness 10 pass; ASan/UBSan clean; `Benchmarks/results/` |
| 045 XAZA True Peak Limiter | 1.0.0 | Implemented, Linux-validated | 8 engine tests pass, ASan/UBSan clean (TP worst 0.068 dB under the ceiling vs 16x reference); pluginval strictness 10 pass; `Benchmarks/results/` |
| 011 XAZA Transparent Comp | 1.0.0 | Implemented, Linux-validated | 9 engine tests pass, ASan/UBSan clean (static curve ≤ 0.049 dB from theory, latency 0); pluginval strictness 10 pass; `Benchmarks/results/` |
| 031 XAZA Multiband Saturator | 1.0.0 | Implemented, Linux-validated | 10 engine tests pass, ASan/UBSan clean (flat sum ±0.0000 dB, constant latency 127 @48k); pluginval strictness 10 pass; `Benchmarks/results/` |
| 058 XAZA Loudness Analyzer | 1.0.0 | Implemented, Linux-validated | 9 engine tests pass (EBU Tech 3341 #1-5, 9, 12, 15-18; Tech 3342 #1-4), ASan/UBSan clean; pluginval strictness 10 pass |
| 055 XAZA Mid Side | 1.0.0 | Implemented, Linux-validated | 9 engine tests pass (bit-exact neutral, mono bass LR4 −38.28 dB @ fc/3, mid ±0.0002 dB), ASan/UBSan clean; pluginval strictness 10 pass |
| 025 XAZA Multiband Comp | 1.0.0 | Implemented, Linux-validated | 9 engine tests pass (flat sum 0.0000 dB, static curve ±0.15 dB, band isolation, M/S), ASan/UBSan clean; pluginval strictness 10 pass |
| 023 XAZA Transient Shaper | 1.0.0 | Implemented, Linux-validated | 8 engine tests pass (level-independent ±0.0008 dB, steady tone 0.000 dB, bit-exact neutral), ASan/UBSan clean; pluginval strictness 10 pass |
| 021 XAZA Resonance Suppressor | 1.0.0 | Implemented, Linux-validated | 7 engine tests pass (exact latency N, untouched pass-through, 2.5 kHz resonance −11.97 dB with noise ±0.03 dB, M/S routing), ASan/UBSan clean; pluginval strictness 10 pass |
| 022 XAZA Tonal Balance | 1.0.0 | Implemented, Linux-validated | 6 engine tests pass (exact latency N, amount 0 exact, white noise +3.01 → +0.11 dB/oct with target 0, limits, gate/hold), ASan/UBSan clean; pluginval strictness 10 pass |
| 026 XAZA De-Esser | 1.0.0 | Implemented, Linux-validated | 6 engine tests pass (bit-exact idle in 3 modes, Split sibilance −4.16 dB with voice −0.003 dB, relative detection level-independent 0.000000 dB, lookahead 2 ms), ASan/UBSan clean; pluginval strictness 10 pass |
| 027 XAZA Spectral Ducker | 1.0.0 | Implemented, Linux-validated | 5 engine tests pass (no sidechain = delayed input exactly, 1 kHz sidechain cuts main −10.30 dB at 1 kHz with ±0.09 dB elsewhere, amount/range/release exact), ASan/UBSan clean; pluginval strictness 10 pass |
| 024 XAZA Adaptive Tone | 1.0.0 | Implemented, Linux-validated | 5 engine tests pass (bit-exact neutral, applied = displayed curve < 0.01 dB, depth vs level exact to 0.05 dB, Level Comp pink noise −0.00 dB), ASan/UBSan clean; pluginval strictness 10 pass |
| 053 XAZA Bass Stereo | 1.0.0 | Implemented, Linux-validated | 5 engine tests pass (flat mid/side 0.00000 dB at 100 %, side −48 dB at 20 Hz with band 1 mono at 80 Hz, mid untouched, correlation meters exact), ASan/UBSan clean; pluginval strictness 10 pass |
| 054 XAZA Stereo Widener | 1.0.0 | Implemented, Linux-validated | 5 engine tests pass (mono sum error −142.5 dB in every mode, bit-exact neutral, correlation vs amount equal to theory ±0.002, low cut −70 dB at 40 Hz), ASan/UBSan clean; pluginval strictness 10 pass |
| 056 XAZA Multiband Imager | 1.0.0 | Implemented, Linux-validated | 4 engine tests pass (neutral flat 0.00000 dB, mono-sum magnitude 0.00000 dB at maximum settings, bands independent, band correlation = theory), ASan/UBSan clean; pluginval strictness 10 pass |
| 059 XAZA Spectrum Analyzer | 1.0.0 | Implemented, Linux-validated | 6 engine tests pass (pass-through bit exact, sine level -6.021 dB on/off bin for FFT 4096-32768, pink flat 0.21 dB spread with 3 dB/oct), ASan/UBSan clean; pluginval strictness 10 pass |
| 057 XAZA AB Compare | 1.0.0 | Implemented, Linux-validated | 6 engine tests pass (A bit exact, loudness match error -0.003 LU short-term / -0.000 LU integrated, smooth fade, held match in silence, block-size independent), ASan/UBSan clean; pluginval strictness 10 pass |
| 020 XAZA Bus Comp | 1.0.0 | Implemented, Linux-validated | 5 engine tests pass (static curve 0.0000 dB vs theory FF and FB, attack/release 63 % times within 5 %, Auto 150 ms vs 1500 ms, bit exact below knee and at Mix 0, block-size independent), ASan/UBSan clean; pluginval strictness 10 pass |
| 016 XAZA FET Comp | 1.0.0 | Implemented, Linux-validated | 6 engine tests pass (delayed bit-exact below knee, static curves 0.0000 dB vs formula incl. All, attack/release within 1 sample / 0.02 ms, Color THD -45.7 dB, alias -147 dBc, colour path flat ±0.011 dB, Mix 0 exact, block-size independent), ASan/UBSan clean; pluginval strictness 10 pass |
| 017 XAZA Opto Comp | 1.0.0 | Implemented, Linux-validated | 5 engine tests pass (bit exact below knee, static curve 0.0000 dB vs formula, two-stage release 90 % in 3478 ms vs model 3466 ms after 8 s and 238 ms after 50 ms, SC HPF, Mix 0 exact, block-size independent), ASan/UBSan clean; pluginval strictness 10 pass |
| 018 XAZA Character Comp | 1.0.0 | Implemented, Linux-validated | 6 engine tests pass (delayed bit-exact below threshold, 8 ratio curves 0.0000 dB vs formula, times within 1 sample, detector HP/Band measured, 2nd/3rd harmonic modes with DC < -188 dBFS and alias -133 dBc, click-free mode switch, Mix 0 exact, block-size independent), ASan/UBSan clean; pluginval strictness 10 pass |
| 019 XAZA Master Comp | 1.0.0 | Implemented, Linux-validated | 6 engine tests pass (bit-exact below knee, curves with knee 0/6/12/24 dB 0.0000 dB vs formula, peak release 690.5 ms vs theory 690.8, RMS release 418.4 ms vs continuous model 418.6, crest 6 vs 24 on clicks -3.88 / -0.0000 dB, link 0/50/100 % exact, Mix 0 exact, block-size independent), ASan/UBSan clean; pluginval strictness 10 pass |
| 012 XAZA Multimode Comp | 1.0.0 | Implemented, Linux-validated | 8 engine tests pass (unchanged below knee in 9 mode/stereo cases, curves 0.0000 dB vs formula in 3 modes, Clean release 100.00 ms, Program release 765.9 ms vs formula 765.9, Smooth THD -37.7 vs Clean -30.7 dB, SC HPF 50 Hz GR -12.71 -> 0.00 dB, M/S and Dual leave the quiet channel unchanged, Mix 0 exact, block-size independent), ASan/UBSan clean; pluginval strictness 10 pass |
| 013 XAZA Dual Stage Comp | 1.0.0 | Implemented, Linux-validated | 7 engine tests pass (delayed bit-exact with stages off / below thresholds, stage and series curves 0.0000 dB vs formula, stage-1 recovery 426 ms after 50 ms vs 2108 ms after 8 s, model within 0.07 dB, stage-2 times within 1 sample / 0.01 ms, Warm/Iron colour with DC < -183 dBFS and alias -132 dBc, M/S leaves the Side unchanged, Mix 0 exact, block-size independent), ASan/UBSan clean; pluginval strictness 10 pass |
| 014 XAZA Tube Opto Comp | 1.0.0 | Implemented, Linux-validated | 7 engine tests pass (delayed bit-exact with colour 0, curves 0.0000 dB vs formula, release memory 253.7 ms after 0.1 s vs 848.4 ms after 8 s at 200 ms setting, SC HPF, colour scales linearly (6.021 dB at half), DC < -172 dBFS, alias <= -127 dBc, M/S leaves the Side unchanged, Mix 0 exact, block-size independent), ASan/UBSan clean; pluginval strictness 10 pass |
| 015 XAZA Precision Comp | 1.0.0 | Implemented, Linux-validated | 7 engine tests pass (delayed bit-exact in 6 styles with lookahead 0-10 ms, curves with range and auto gain 0.0000 dB vs formula, lookahead 5 ms starts 240 samples early, SC HPF/LPF and audition (-40.01 dB = filter), release per style equal to formula, link 0/100 %, Mix 0 exact, block-size independent), ASan/UBSan clean; pluginval strictness 10 pass |
| Compression family 011-020 | — | Complete | — |
| 002 XAZA Phase EQ | 1.0.0 | Implemented, Linux-validated | 7 engine tests pass (neutral 1.5e-8 in 3 modes, magnitude vs design 0.0000/0.0022/0.0052 dB, linear phase = pure delay, mixed = blend x minimum phase <= 0.003 rad from 200 Hz, pre-echo -3.03/-9.05/-44.61 dB, M/S exact, block-size independent, latency N/2+N/32), ASan/UBSan clean; pluginval strictness 10 pass |
| Other 72 items | — | Not started | `MASTER_PLAN.md` |

## Platforms
- Linux x64: built and tested in this lab.
- Windows 11 x64 / macOS: built, tested and pluginval-checked by `.github/workflows/lab-precision-clip.yml` and `lab-precision-eq.yml`. No local Windows run yet.
- DAW (REAPER/FL Studio): not tested yet — see KNOWN_ISSUES.md.

## Sanitizers
- ASan+UBSan (GCC, -O1, Debug), 2026-12-20: Core 18 cases and Clip 9 cases pass with no sanitizer reports.
- 2026-12-21: Precision EQ engine 9 cases and Core 19 cases pass with no sanitizer reports.
- 2026-12-21: Precision EQ 1.1.0 engine 12 cases pass with no sanitizer reports.
- 2026-12-21: Precision EQ 1.2.0 (resonance mode) engine 16 cases pass with no sanitizer reports; pluginval strictness 10 pass.
- 2026-12-21: Precision EQ 1.3.0 (harmonic tracking) engine 18 cases pass, no sanitizer reports; pluginval strictness 10: 10 of 11 runs pass, 1 isolated segfault not reproducible (K-012).
