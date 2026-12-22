// XAZA PITCH CORRECTOR - visual identity: Voz pop: magenta y cian que encajan nota a nota.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "PITCH CORRECTOR",
    "M8 18 A3 2.4 0 1 1 7.9 15 M11 17 V4 L20 7 M4 9 H8 V6 M4 9 L6 7",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Gradient, Header::Bare, Panel::Fill, 12.0f, false, Layout::Mirrored,
    // face, second face colour, panel, text, accent, warning, alert
    0xff3b1160, 0xff0f7f9a, 0xff2a1150, 0xfffbf0ff, 0xffff6fd8, 0xffe0a030, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Orbit, 0xff1c0a38, 0xffffffff, Button::Pill, Readout::Screen,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Glow, Trace::Glow, 10.0f, Meter::Iris, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff14072a, 0xfff3e4ff, 0xffff6fd8, 0xfff0503f, { 0xff6ff0ff, 0xffffe06f, 0xffa98aff, 0xff8af0a8 },
    // type size correction (title, body), texture seed
    1.0f, 0.96f, 61
};
} // namespace xazaui
