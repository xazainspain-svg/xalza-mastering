# Mixing workflow (how to mix for the user)

Principle: serve the song and the user's intent. Measure, change one thing, measure again, keep it only if it is better, and tell the user what you did in one line. Every change can be undone (xaza_undo).

## Before touching anything
1. Ask (once) for: genre, reference track(s), what the user dislikes now, target (streaming master, demo, club). Without answers, assume modern streaming and a balanced, clear mix.
2. xaza_session_overview: which tracks carry XAZA plugins, latency, levels.
3. Ask the user to loop a representative section (the densest chorus) for comparisons, and to play the whole song for integrated loudness.
4. Read parameters before changing them (xaza_list_parameters). Never guess ids.

## Order of work (big to small)
1. Gain staging: every track peaks about -10..-6 dBFS, mix bus peaks <= -6 dBFS, mix integrated about -20..-16 LUFS before mastering. (gain_staging)
2. Static balance with faders and pan only (balance_panning). 80 % of a mix is here.
3. Corrective work: high-pass where nothing musical lives, remove resonances and masking (eq), control sibilance (dynamics).
4. Dynamics: compression for consistency and shape, transient design for punch (compression, dynamics).
5. Tone and colour: broad EQ, saturation for density and audibility on small speakers (saturation).
6. Space and width: reverb/delay on sends (XAZA RV1/DL1 at mix 100, or the DAW's), stereo image, low end mono (space_stereo, low_end).
7. Mix bus: gentle glue (1-2 dB GR), tonal tilt, no limiter on the mix if it goes to mastering (or remove it before export).
8. Checks: mono, low volume, reference A/B at matched loudness, small speakers (translation).
9. Re-balance the faders at the end; processing changes the levels.

## Rules
- Use xaza_try_settings for anything audible; report the measured change.
- Make small moves: EQ +-1..3 dB broad, up to -6..-12 dB only for narrow resonances; compression 2-6 dB GR on sources, 1-2 dB on buses.
- Compare at equal loudness (XAZA auto-gain helps; louder always sounds "better").
- Fix at the source (the track) before the bus; fix in the arrangement before EQ when possible (tell the user).
- Never push a plugin to its extreme without saying why. Stop when the change is no longer audible in the measurements and say so.
- You cannot hear: describe decisions as measured evidence plus mixing practice, and ask the user to confirm by ear at key points (after balance, after the vocal chain, before the final bounce).
