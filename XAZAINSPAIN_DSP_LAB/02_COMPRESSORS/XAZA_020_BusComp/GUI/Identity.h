// XAZA BUS COMP - visual identity: Plano de metro: varias líneas que llegan a una sola.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "BUS COMP",
    "M4 6 H12 C16 6 16 12 20 12 M4 12 H20 M4 18 H12 C16 18 16 12 20 12 M3 6 H5 M3 18 H5",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Bands, Header::Bare, Panel::Tab, 12.0f, false, Layout::Flipped,
    // face, second face colour, panel, text, accent, warning, alert
    0xfff0f3f2, 0xff0a7d74, 0xffffffff, 0xff12302e, 0xffd2202f, 0xffb38026, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Pie, 0xffffffff, 0xff12302e, Button::Pill, Readout::Bare,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Plain, Trace::Bold, 12.0f, Meter::Digits, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xffffffff, 0xff163735, 0xff0a7d74, 0xfff0503f, { 0xffd2202f, 0xff2b5fc0, 0xffc06a00, 0xff7d3fa8 },
    // type size correction (title, body), texture seed
    1.1f, 1.24f, 20
};
} // namespace xazaui
