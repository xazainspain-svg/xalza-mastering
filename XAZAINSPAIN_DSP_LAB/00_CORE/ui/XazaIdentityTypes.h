// Vocabulary of the XAZA skin kit: what a plug-in may choose for its own face. Used by GUI/Identity.h.
#pragma once
#include <cstdint>

namespace xazaui
{
enum class Material { Flat, Enamel, BrushedH, BrushedV, Hammered, Wood, Grid, Stripes, Bands, SplitV, SplitH, Aurora, Gradient, Perforated, Weave,
                      Bricks, Contours, Rings, Marble, Chequer, Hazard, Rays, Curtain };
enum class Header { Plain, Bare, Block, Bar, Plate, Badge, Ruled };
enum class Panel { Fill, Outline, Brackets, TopRule, Recess, Raised, Tab, Open, Double };
enum class Knob { Arc, Skirted, Machined, ChickenHead, LedRing, Pie, Fluted, Drafted, Capped, Segments, GlassDome, Square, HexNut, Orbit, Reel, Radar,
                  Drop, Fader, Wheel, Tank };
enum class Button { Solid, Pill, Push, Lamp, Underline, Frame };
enum class Screen { Plain, Scanlines, Glow, Paper, Lcd, Horizon };
enum class Trace { Line, Fine, Bold, Glow, Dots, Dashed, Double };
enum class Readout { Boxed, Bare, Screen };
enum class Meter { Dial, Vu, Ladder, Tower, Digits, Bubble, Iris };
enum class Layout { Standard, Mirrored, Flipped, Turned };   // as laid out | left-right | top-bottom | both

struct Identity
{
    const char* title;
    const char* emblem;                       // SVG path on a 24 x 24 grid, stroked
    // faceplate
    Material material; Header header; Panel panelStyle; float radius; bool screws; Layout layout;
    std::uint32_t face, faceAlt, panel, text, accent, warn, alert;
    // controls
    Knob knob; std::uint32_t knobBody, knobMark; Button button; Readout readout;
    // displays
    Screen screenFx; Trace traceStyle; float screenRadius; Meter meter; std::uint32_t meterPlateArgb;
    std::uint32_t screen, screenText, trace, screenAlert, series[4];
    // type: optical size correction of the embedded faces
    float titleScale, bodyScale;
    int seed;
};
} // namespace xazaui
