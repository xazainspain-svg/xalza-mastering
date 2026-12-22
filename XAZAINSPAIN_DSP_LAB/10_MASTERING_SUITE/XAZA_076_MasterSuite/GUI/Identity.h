// XAZA MASTER SUITE - visual identity: Negro y platino: la pieza que reúne a todos.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "MASTER SUITE",
    "M3 7 H9 V13 H3 Z M15 7 H21 V13 H15 Z M9 10 H15 M9 17 H15 V22 H9 Z M6 13 V19.5 H9 M18 13 V19.5 H15",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Weave, Header::Plate, Panel::Raised, 4.0f, true, Layout::Standard,
    // face, second face colour, panel, text, accent, warning, alert
    0xff0d0e10, 0xff0d0e10, 0xff191b1f, 0xfff2efe8, 0xffcfc6b2, 0xffe0a030, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Capped, 0xff23262b, 0xfff7f1e2, Button::Frame, Readout::Boxed,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Glow, Trace::Line, 6.0f, Meter::Vu, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff08090b, 0xffeee9dd, 0xffe6d6a8, 0xfff0503f, { 0xff7fd0f0, 0xfff09a7f, 0xffb9a2f0, 0xff9fe0a8 },
    // type size correction (title, body), texture seed
    0.9f, 1.0f, 76
};
} // namespace xazaui
