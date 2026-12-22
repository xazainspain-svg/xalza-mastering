// XAZA BUCKET DELAY - visual identity: Cubos de agua pasando de mano en mano.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "BUCKET DELAY",
    "M4 8 H20 L18 21 H6 Z M4 8 C4 3 20 3 20 8 M6 13 C9 11 11 15 14 13 S17 12 19 13",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Flat, Header::Bar, Panel::Fill, 6.0f, true, Layout::Turned,
    // face, second face colour, panel, text, accent, warning, alert
    0xffd9e4ea, 0xff1f6fb2, 0xfff0f5f8, 0xff14283a, 0xff1f6fb2, 0xffac7b25, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Tank, 0xffdfe9ef, 0xff14283a, Button::Lamp, Readout::Boxed,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Lcd, Trace::Line, 6.0f, Meter::Dial, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff10283c, 0xffe2f2fd, 0xff6fd0ff, 0xfff0503f, { 0xffffcf5a, 0xffff8f7a, 0xffb8f08a, 0xffd3b0ff },
    // type size correction (title, body), texture seed
    1.1f, 1.0f, 73
};
} // namespace xazaui
