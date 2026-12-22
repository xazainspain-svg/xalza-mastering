// XAZA AB COMPARE - visual identity: A azul contra B naranja.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "AB COMPARE",
    "M2 19 L7 5 L12 19 M4 14 H10 M15 5 V19 M15 5 H18 A3.3 3.3 0 0 1 18 12 H15 M18 12 A3.5 3.5 0 0 1 18 19 H15",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::SplitV, Header::Bare, Panel::Raised, 10.0f, false, Layout::Flipped,
    // face, second face colour, panel, text, accent, warning, alert
    0xff2f6fd6, 0xfff28a1e, 0xfff7f7f5, 0xff1c2430, 0xff1f56b0, 0xffac7b25, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Tank, 0xffffffff, 0xff1c2430, Button::Solid, Readout::Boxed,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Plain, Trace::Line, 10.0f, Meter::Dial, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xffffffff, 0xff24303f, 0xff1f56b0, 0xfff0503f, { 0xffc25a00, 0xff7a3f9c, 0xff2f7d32, 0xffb3202c },
    // type size correction (title, body), texture seed
    0.88f, 1.0f, 57
};
} // namespace xazaui
