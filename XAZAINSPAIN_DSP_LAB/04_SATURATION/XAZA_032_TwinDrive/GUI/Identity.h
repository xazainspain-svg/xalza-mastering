// XAZA TWIN DRIVE - visual identity: Azul de carreras con doble franja blanca.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "TWIN DRIVE",
    "M8 5 A5 5 0 1 1 7.9 5 M16 9 A5 5 0 1 1 15.9 9",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Stripes, Header::Bare, Panel::Raised, 8.0f, false, Layout::Mirrored,
    // face, second face colour, panel, text, accent, warning, alert
    0xff1746c7, 0xffffffff, 0xff1b52e4, 0xffffffff, 0xffffffff, 0xffe8b864, 0xfff5b0aa,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Fluted, 0xfff5f7fb, 0xffe5202b, Button::Push, Readout::Boxed,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Plain, Trace::Bold, 8.0f, Meter::Dial, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff0a1f5c, 0xffeaf0ff, 0xffffffff, 0xfff0503f, { 0xffff5a5f, 0xff7fd0ff, 0xffffd84d, 0xffa8f0b0 },
    // type size correction (title, body), texture seed
    1.0f, 1.24f, 32
};
} // namespace xazaui
