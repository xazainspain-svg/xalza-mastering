// XAZA AIR EQ - visual identity: Cielo claro, trazo mínimo y mucho aire.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "AIR EQ",
    "M3 9 H14 A3 3 0 1 0 11 6 M3 13 H19 A3 3 0 1 1 16 16 M3 17 H10 A2 2 0 1 1 8 19",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Gradient, Header::Bare, Panel::Open, 16.0f, false, Layout::Flipped,
    // face, second face colour, panel, text, accent, warning, alert
    0xffeaf6ff, 0xffbfe0f7, 0xfff4fbff, 0xff17405f, 0xff1177b8, 0xffaf7d26, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Capped, 0xffffffff, 0xff1177b8, Button::Pill, Readout::Bare,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Horizon, Trace::Fine, 16.0f, Meter::Digits, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xfff8fdff, 0xff1b4a6b, 0xff1177b8, 0xfff0503f, { 0xffc2561f, 0xff6b52c9, 0xff2b8a4b, 0xffb53a78 },
    // type size correction (title, body), texture seed
    1.15f, 1.02f, 9
};
} // namespace xazaui
