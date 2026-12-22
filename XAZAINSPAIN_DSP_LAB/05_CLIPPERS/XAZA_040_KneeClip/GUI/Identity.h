// XAZA KNEE CLIP - visual identity: Mostaza y tinta: una línea que dobla la rodilla.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "KNEE CLIP",
    "M4 21 L10 12 Q11 10 13.5 10 H21 M10 12 L6.5 7.5",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Flat, Header::Block, Panel::TopRule, 0.0f, false, Layout::Turned,
    // face, second face colour, panel, text, accent, warning, alert
    0xffc79a1e, 0xffc79a1e, 0xffdab043, 0xff1d1706, 0xff1d1706, 0xff745319, 0xff9f3129,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Drafted, 0xffdab043, 0xff1d1706, Button::Solid, Readout::Bare,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Paper, Trace::Bold, 0.0f, Meter::Ladder, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xfffbf3d9, 0xff2b2208, 0xff7a4a00, 0xffe84d3d, { 0xffa62a1a, 0xff1a5f8f, 0xff6a2f86, 0xff2f6f2a },
    // type size correction (title, body), texture seed
    1.15f, 1.0f, 40
};
} // namespace xazaui
