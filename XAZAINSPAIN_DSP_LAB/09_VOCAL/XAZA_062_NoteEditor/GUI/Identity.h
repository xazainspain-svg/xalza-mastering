// XAZA NOTE EDITOR - visual identity: Partitura en tinta azul.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "NOTE EDITOR",
    "M3 6 H21 M3 10 H21 M3 14 H21 M3 18 H21 M10 17 A2.4 1.8 0 1 1 9.9 14.4 M12 16 V4 L17 6",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Flat, Header::Ruled, Panel::Open, 0.0f, false, Layout::Standard,
    // face, second face colour, panel, text, accent, warning, alert
    0xfff6f0dc, 0xfff6f0dc, 0xfff6f0dc, 0xff1b2550, 0xff27409c, 0xffa87824, 0xffe4473b,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Drafted, 0xfff6f0dc, 0xff27409c, Button::Underline, Readout::Bare,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Paper, Trace::Fine, 0.0f, Meter::Dial, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xfffffbee, 0xff1f2a58, 0xff27409c, 0xfff0503f, { 0xffb03a1a, 0xff0f7a6a, 0xff8a5a00, 0xff9a2a6a },
    // type size correction (title, body), texture seed
    1.0f, 1.04f, 62
};
} // namespace xazaui
