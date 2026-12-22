// XAZA ADAPTIVE TONE - visual identity: Camaleón: verdes que cambian de un extremo al otro.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "ADAPTIVE TONE",
    "M4 14 C4 8 9 5 14 5 C18 5 21 8 21 11 C21 14 19 15 17 15 H9 C6 15 6 19 9 19 C11 19 11 17 9.5 17 M16.5 9 A1 1 0 1 1 16.4 9",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Gradient, Header::Badge, Panel::Fill, 20.0f, false, Layout::Turned,
    // face, second face colour, panel, text, accent, warning, alert
    0xff1f7a4d, 0xffb7c92b, 0xff14402c, 0xfff4ffe6, 0xffcdea3c, 0xffe0a030, 0xffeb5d53,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Drop, 0xff0e2c1f, 0xffcdea3c, Button::Pill, Readout::Bare,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Horizon, Trace::Bold, 20.0f, Meter::Iris, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff0b2519, 0xffeffadd, 0xffcdea3c, 0xfff0503f, { 0xffffb24a, 0xff6fe0d8, 0xffff93b0, 0xffb9a4ff },
    // type size correction (title, body), texture seed
    1.0f, 0.96f, 24
};
} // namespace xazaui
