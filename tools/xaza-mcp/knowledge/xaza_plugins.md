# Which XAZA plugin for what (product name = folder)

Ids differ per plugin: always read them with xaza_list_parameters. Most XAZA plugins have auto-gain (they compensate only their own level change), "latency" Standard/Low and "output".

| Plugin | Use it for | Key parameters |
|---|---|---|
| EQ8 (Eq) | 8-band EQ, M/S per band, zero-latency / natural / linear phase | per-band f/gain/q/type/route, phase |
| DQ3 (DynEq) | dynamic EQ: intermittent resonances, harsh notes, boomy notes, sibilance | f, q, thr, range, shape, route, attack, release |
| RS1 (Spectra) | automatic resonance suppression, spectral compression | depth, sharpness, selectivity, compress, tilt |
| C1 (Comp) | compressor with VCA/opto/FET/valve/digital characters, peak/RMS, FF/FB, upward | character, detector, topology, direction, threshold, ratio, knee, attack, release, autoRelease, scHpf, makeup, mix |
| MB4 (Multiband) | multiband dynamics | x1..x3 crossovers, thr, ratio, gain per band, attack, release, mix |
| DS1 (DeEss) | de-essing (split band / wide / shelf) | freq, threshold, range, mode, listen |
| TS1 (Transient) | attack/sustain shaping, per band or M/S | attack, sustain, speed, split, route, mix |
| UX1 (Expand) | anti-compression, restore dynamics | restore, tilt |
| PX1 (Impact) | spectral punch | impact, impactTone |
| MD1 (Micro) | micro-dynamics / detail | micro |
| CL1 (Clip) | oversampled clipper for peaks | drive, ceiling, knee, mix |
| HS1 (Sat) | harmonic saturation | drive, type, tone, mix |
| SI3 (Stereo) | width per band, mono bass, imager, rotation, balance | split1/2, wLow/wMid/wHigh, monoBelow, balance, safety |
| SC1 (StereoFix) | fix phase/imbalance, mono bass | stereoFix, monoBelow, balanceFix |
| RM1 (Reference) | learn the mix, compare and match a reference | actions learn_mix, load_reference, match_reference; match % |
| TUNE | vocal pitch correction | key, scale, retune, humanize, formant... |
| TL1 (Limiter) | true-peak limiter (mastering, or bus safety) | input, ceiling, release, clip |
| LX1 (Maximizer) | loudness to a platform target | platform, target, drive, ceiling |
| MC1 (Master) | complete mastering chain | eq/comp/width/sat/limiter sections |
| SCOPE (Meter) | LUFS/LRA/TP metering on any track | (meters only) |

## Mixing plugins (if installed)
| Plugin | Use it for | Key parameters |
|---|---|---|
| CS1 (Strip) | channel strip for every track: trim/polarity > HPF/LPF > gate > EQ<>comp > sat > balance/width. Latency 94 samples @48k | inTrim, invert, hpfOn/hpf/hpfSlope, lpfOn/lpf, gateOn/gateThr/gateRange/gateRelease, lowG/lowF, lmG/lmF/lmQ, hmG/hmF/hmQ, highG/highF, compOn/compChar/compThr/compRatio/compAttack/compRelease/compMakeup/compMix, order, satOn/satDrive/satType, pan, width, output |
| GT1 (Gate) | gate/expander with external key | mode, key, threshold, hysteresis, ratio, range, attack, hold, release, scHpf, scLpf, lookahead, listen |
| SD1 (Duck) | sidechain ducking (kick > bass) or tempo pumping | source, threshold, depth, attack, hold, release, rate, band, split, scHpf, scLpf, lookahead. Does nothing without a sidechain signal in Sidechain mode |
| DL1 (Delay) | tempo delay, ping-pong, filtered/driven/modulated repeats | sync, division, time, mode, offset, feedback, hpf, lpf, drive, modDepth, modRate, duck, width, mix |
| RV1 (Reverb) | algorithmic reverb | predelay, size, decay (RT60 s), bass, damp, diffusion, early, mod, lowCut, highCut, width, duck, mix |
| FC1 (FET comp) | fast, aggressive FET compression: vocals, drums, room, parallel smash | input, ratio{4:1,8:1,12:1,20:1,All}, attack 0.02-0.8 ms, release 50-1100 ms, scHpf, key, mix |
| OC1 (Opto comp) | smooth programme-dependent levelling: vocals, bass | reduction 0-100, mode{Compress,Limit}, emphasis, makeup, key, mix |
| BC1 (Bus comp) | VCA bus glue: drum bus, mix bus (1-2 dB) | threshold, ratio{1.5,2,4,10}, attack{0.1..30 ms}, release{0.1..1.2 s,Auto}, scHpf{Off,60,90,150}, makeup, key, mix |
| VC1 (Vari-mu) | thick, slow glue; ratio rises with level: bus, master, vocal | input, threshold, ratio 1.5-8, attack{1..60 ms}, release{0.2..3 s,Auto}, scHpf, key, mix |
| CQ1 (Console EQ) | musical 4-band console EQ with filters for tracks | hpfOn/hpf, lpfOn/lpf, lfG/lfF/lfBell, lmG/lmF/lmQ, hmG/hmF/hmQ, hfG/hfF/hfBell, qMode{Constant,Proportional} |
| PQ1 (Passive EQ) | passive-style broad tone: low boost+atten trick, air | lowF{20,30,60,100}, lowBoost/lowAtten 0-10, highF{3k..16k}, highBoost, bandwidth, attenF{5k,10k,20k}, highAtten |
| MO1 (Modulation) | chorus/flanger/phaser for width and movement | mode, rate, sync, depth, delay, feedback, spread, mix |
| VD1 (Vocal de-esser) | dedicated vocal de-esser (relative detection follows the voice level) | freq, q, threshold, range, mode{Split,Wide}, detect{Absolute,Relative}, release, listen |
- All mixing plugins have analog colour: "colorModel" (Tape/Tube/Console) and "color" (0-100 %, default 35). Lower "color" (0-15 %) for transparent work, raise it for density/character.
- All mixing plugins have "autoGain" on by default (compensates the colour; level stays the same) and "output". Latency @48k: CS1 94 samples, the others 63 (+ lookahead on GT1/SD1).
- Sends: DL1/RV1 at mix=100 on return tracks.
- Choosing a compressor: FC1 = fast/aggressive, OC1 = smooth vocals/bass, BC1 = bus glue, VC1 = thick slow glue, C1 = all-round precise. Choosing an EQ: CQ1 = musical track EQ, PQ1 = broad passive tone, EQ8 = surgical/M-S/linear, DQ3 = dynamic.
- A typical track: CS1 (cleanup, tone, comp) or CQ1 > FC1/OC1 > VD1/DS1 (vocals) > HS1/CL1 if needed. Buses: BC1 or VC1 glue, TS1, SI3. Width/movement: MO1.

Mixing with XAZA: put SCOPE (or any XAZA plugin) on the mix bus to measure the whole mix; put EQ8/C1/DS1/TS1/HS1 on tracks; keep TL1/LX1/MC1 for the master stage only.
