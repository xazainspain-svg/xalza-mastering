// XAZA FET COMP - visual identity: Amarillo de alta tensión: rápido y sin adornos.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "FET COMP",
    "M13 2 L5 14 H11 L10 22 L19 9 H13 Z",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Hazard, Header::Block, Panel::Fill, 0.0f, false, Layout::Flipped,
    // face, second face colour, panel, text, accent, warning, alert
    0xfff2d21b, 0xff17170f, 0xfff8e04a, 0xff17170f, 0xff17170f, 0xff996d21, 0xffd14136,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Fluted, 0xff17170f, 0xfff2d21b, Button::Solid, Readout::Screen,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Plain, Trace::Bold, 0.0f, Meter::Tower, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff17170f, 0xfffbf0b0, 0xfff2d21b, 0xfff0503f, { 0xffff6b35, 0xff6fd3ff, 0xffff9ad0, 0xff9be05a },
    // type size correction (title, body), texture seed
    0.88f, 1.24f, 16
};
} // namespace xazaui
