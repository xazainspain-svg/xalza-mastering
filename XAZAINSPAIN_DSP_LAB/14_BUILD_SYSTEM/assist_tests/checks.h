// Known answers of the synthetic material (main.cpp). v ("id") = value the assistant left in the control; has ("text") = the sentence says so.
[[maybe_unused]] auto after = [&] { return host (p, c, c.in.size()).cut ((int) sr, c.in.size() - 2 * (int) sr); };
[[maybe_unused]] const double lufs = loudness (c.in);
switch (number)
{
    case 1: has ("440 Hz"); has ("3.1 kHz"); expect (v ("b24_gain") < -2.0, "the build-up is cut"); break;
    case 2: has ("Linear"); near (v ("b1Freq"), 36.0, 6.0, "low cut under a 49 Hz bass"); break;
    case 3: near (v ("aHighGain") - v ("bHighGain"), 4.0, 1.5, "right side was 5 dB brighter at 4 kHz"); break;
    case 8: case 29: case 59: has ("A1"); break;
    case 9: expect (v ("air") > 1.0, "a dull mix gets air"); break;
    case 10: expect (v ("b3Sc") > 0.5, "listens to the sidechain"); break;
    case 15: case 32: has ("I hear a voice"); break;
    case 20: has ("100.0 BPM"); break;
    case 21: near (v ("low") * v ("high"), 3150.0 * 5200.0, 1.2e7, "centre of the harsh zone"); break;
    case 26: near (v ("freq"), 7200.0, 500.0, "S sounds"); break;
    case 45: near (loudness (after()), -14.0, 0.8, "LUFS"); expect (truePeak (after()) <= -0.9, "true peak"); break;
    case 49: near (loudness (after()), -10.0, 0.8, "LUFS"); break;
    case 52: near (loudness (after()), -8.0, 0.8, "LUFS"); break;
    case 53: expect (monoLoss (band (after(), 25.0, 120.0)) < 0.4, "bass survives in mono"); break;
    case 54: near (rms (after().mid()), rms (c.in.cut ((int) sr, c.in.size() - 2 * (int) sr).mid()), 0.6, "mono sum"); break;
    case 55: expect (v ("invr") > 0.5, "right polarity"); expect (correlation (after()) > 0.6, "correlation"); break;
    case 60: near (said.fromFirstOccurrenceOf ("error of the room is +", false, false).getDoubleValue(), 9.0, 1.2, "room mode"); break;
    case 63: near (v ("maxShift"), 0.0, 0.1, "search range"); has ("80 ms late"); break;
    case 64: near (said.fromFirstOccurrenceOf (" off, ", false, false).getDoubleValue(), 40.0, 6.0, "cents"); break;
    case 65: expect (v ("declip") + v ("declick") + v ("dehum") + v ("denoise") > 3.5, "all four faults"); has ("50 Hz"); near (v ("clipLevel"), -2.1, 0.3, "clip level"); break;
    case 66: has ("100.0 BPM"); break;
    case 68: has ("93.0 BPM"); near (v ("timeL"), 483.9, 4.0, "dotted eighth"); break;
    case 72: near (loudness (after()), -18.0, 1.0, "LUFS"); break;
    case 74: near (v ("decay"), 0.8, 0.12, "decay"); near (v ("lowMul"), 1.5, 0.25, "lows"); break;
    case 76: expect (truePeak (after()) <= -0.9, "true peak"); near (loudness (after()), -12.6, 1.2, "LUFS"); break;   // the chorus reaches -12, the whole take a little less
    default: break;
}
