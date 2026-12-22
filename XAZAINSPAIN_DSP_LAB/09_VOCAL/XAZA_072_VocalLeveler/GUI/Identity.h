// XAZA VOCAL LEVELER - visual identity: Nivel de burbuja: la voz siempre a nivel.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "VOCAL LEVELER",
    "M2 8 H22 V16 H2 Z M9 8 V16 M15 8 V16 M12 10.5 A1.6 1.6 0 1 1 11.9 10.5",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Flat, Header::Plain, Panel::Recess, 9.0f, false, Layout::Mirrored,
    // face, second face colour, panel, text, accent, warning, alert
    0xffd9d5cd, 0xffd9d5cd, 0xffe8e5df, 0xff26302a, 0xff2f7a1f, 0xff9d7022, 0xffd94338,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Tank, 0xfff7f6f2, 0xff26302a, Button::Push, Readout::Boxed,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Lcd, Trace::Line, 9.0f, Meter::Bubble, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff22301a, 0xffeef7d8, 0xffb9e84a, 0xfff0503f, { 0xffffb84d, 0xff6fd8e8, 0xffff8f8f, 0xffd3a6f5 },
    // type size correction (title, body), texture seed
    1.0f, 1.0f, 72
};
} // namespace xazaui
