// XAZA CLASSIC REVERB - visual identity: Sala de columnas en mármol y oro.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "CLASSIC REVERB",
    "M2 8 L12 2 L22 8 Z M4 8 V19 M9.3 8 V19 M14.6 8 V19 M20 8 V19 M2 21 H22",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Marble, Header::Ruled, Panel::Double, 2.0f, false, Layout::Mirrored,
    // face, second face colour, panel, text, accent, warning, alert
    0xffebe9e6, 0xffebe9e6, 0xfff8f7f5, 0xff2b2622, 0xff8a6417, 0xffac7b25, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Capped, 0xff3a332d, 0xfff4e6c0, Button::Frame, Readout::Bare,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Plain, Trace::Fine, 2.0f, Meter::Vu, 0xfff4efe4,
    // screen, screen text, trace, alert, secondary traces
    0xff1d1a17, 0xfff2ece2, 0xffe0b85a, 0xfff0503f, { 0xffd98f6f, 0xff9fc4e0, 0xffc9a8dc, 0xffa8cf9a },
    // type size correction (title, body), texture seed
    0.9f, 1.02f, 66
};
} // namespace xazaui
