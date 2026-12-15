# EQ

## Approach
- Subtract first (remove what masks), boost second (broad, small). Cut narrow, boost wide.
- High-pass only where there is no useful content (vocals 70-120 Hz, guitars 80-120, hats/overheads 200-500). Not on the kick/bass/808 above their fundamental.
- Solve masking by giving each source its own band: e.g. cut 2-4 kHz on guitars where the vocal presence lives; dip the bass at the kick's punch frequency (or sidechain).
- Judge EQ in context, not solo. Compare at equal loudness (XAZA auto-gain on EQ8/DQ3).
- Use dynamic EQ (DQ3) when a problem only happens sometimes (harsh notes, boomy notes, sibilance); resonance suppression (RS1) for many moving resonances.
- Linear phase (EQ8 "phase") on buses/master or parallel-phase-sensitive material; minimum/zero-latency on tracks.
- M/S EQ: low cut on the Side (below 100-150 Hz) to mono the low end; air boost on the Side to widen without phase tricks.

## Frequency map (what to listen/measure for)
| Range | Character | Too much | Too little |
|---|---|---|---|
| 20-60 Hz | sub, weight | rumble, eats headroom | thin on big systems |
| 60-120 Hz | kick/bass body, 808 | boomy | weak |
| 120-250 Hz | warmth, fullness | muddy, thick | cold |
| 250-500 Hz | mud zone | mud, cardboard | hollow |
| 500-1k Hz | boxiness, body of vocals/snare | boxy, honky | scooped |
| 1-2 kHz | nasal, honk, attack of bass | nasal, telephone | distant |
| 2-5 kHz | presence, intelligibility | harsh, fatiguing | dull, vocal buried |
| 5-9 kHz | sibilance, edge, cymbals | sibilant, brittle | lifeless |
| 10-20 kHz | air, sheen | hiss, glassy | closed |

## Typical moves (starting points, always verify)
- Vocal: HPF 80-100, -2..-4 dB at 250-400 if muddy, -2..-3 dB narrow at a nasal 800-1.2k resonance, +1..+3 dB shelf 10-12k for air, de-ess 5-8k.
- Kick: dip 250-400 (box), boost 50-70 (weight) or 2-4k (click) as needed.
- Snare/clap: body 150-250, crack 1-2k / 4-6k, dip ring.
- Bass/808: keep fundamentals; harmonics 700-1.5k for small speakers (or saturation); dip where kick punches.
- Guitars/keys/pads: HPF, dip 200-400 and 2-4k for vocal room.
- Mix bus: broad tilts only (+-0.5..1.5 dB).
