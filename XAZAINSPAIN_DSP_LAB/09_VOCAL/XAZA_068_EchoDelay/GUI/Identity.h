// XAZA ECHO DELAY - visual identity: Sol retro que se repite en el desierto.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "ECHO DELAY",
    "M3 12 A3 3 0 1 1 3 12.1 M11 7 A7 7 0 0 1 11 17 M14.5 4.5 A11 11 0 0 1 14.5 19.5 M18 2 A15 15 0 0 1 18 22",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Rays, Header::Bar, Panel::Raised, 14.0f, false, Layout::Standard,
    // face, second face colour, panel, text, accent, warning, alert
    0xfff06a2a, 0xffffa24a, 0xff7a2a18, 0xfffff1dd, 0xffffd27a, 0xffe0a030, 0xffee766d,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Orbit, 0xff4a170c, 0xffffd27a, Button::Pill, Readout::Boxed,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Glow, Trace::Bold, 12.0f, Meter::Dial, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff2c0d08, 0xffffe6cf, 0xffffb45a, 0xfff0503f, { 0xffff7f6b, 0xff7fe0d8, 0xfff0a8e0, 0xffcfe07a },
    // type size correction (title, body), texture seed
    0.92f, 0.96f, 68
};
} // namespace xazaui
