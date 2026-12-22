// XAZA DESIGN REVERB - visual identity: Bauhaus: círculo, cuadrado y triángulo.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "DESIGN REVERB",
    "M3 21 V11 H13 V21 Z M16.5 3 A4.5 4.5 0 1 1 16.4 3 M2 9 L7 2 L12 9 Z",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Flat, Header::Bare, Panel::TopRule, 0.0f, false, Layout::Mirrored,
    // face, second face colour, panel, text, accent, warning, alert
    0xffe9e7e1, 0xffe9e7e1, 0xfffbfaf7, 0xff151515, 0xffd62718, 0xffaf7d26, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Pie, 0xfff5c400, 0xff151515, Button::Solid, Readout::Bare,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Plain, Trace::Bold, 0.0f, Meter::Dial, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xfffdfcfa, 0xff1a1a1a, 0xffd62718, 0xfff0503f, { 0xff1d4fb8, 0xffb07a00, 0xff151515, 0xff3a7d44 },
    // type size correction (title, body), texture seed
    1.0f, 0.96f, 74
};
} // namespace xazaui
