// XAZA FINISH LIMITER - visual identity: Bandera de meta.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "FINISH LIMITER",
    "M5 22 V3 M5 4 H20 V14 H5 M10 4 V14 M15 4 V14 M5 9 H20",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Chequer, Header::Bare, Panel::Raised, 3.0f, false, Layout::Mirrored,
    // face, second face colour, panel, text, accent, warning, alert
    0xfff4f4f4, 0xfff4f4f4, 0xffffffff, 0xff111111, 0xffc8101c, 0xffb38026, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Fluted, 0xff1b1b1b, 0xffffffff, Button::Solid, Readout::Boxed,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Plain, Trace::Line, 3.0f, Meter::Ladder, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff141414, 0xfff0f0f0, 0xffff3b47, 0xfff0503f, { 0xffffd23f, 0xff5fc3ff, 0xffb8f06a, 0xffe39bff },
    // type size correction (title, body), texture seed
    1.0f, 1.24f, 51
};
} // namespace xazaui
