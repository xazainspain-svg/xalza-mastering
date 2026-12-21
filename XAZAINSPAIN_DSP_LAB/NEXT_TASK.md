# Next task

**045 — XAZA True Peak Limiter** (06_LIMITERS).

Scope for v1.0:
- Lookahead limiter with provable ceiling in true peak (reuse 00_CORE LookaheadLimiter + TruePeakDetector, the 039 guard design).
- Program-dependent release without pumping; stereo link; optional oversampled path.
- Tests: ceiling vs 16x reference on the test-signal set, latency exact, THD at low GR, block independence, no clicks.

Open from earlier modules: Windows DAW tests of 039 and 001 (KNOWN_ISSUES K-001); 001 linear phase (K-008).
