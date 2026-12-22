// XAZA STAGE LIMITER - visual identity: Telón de teatro y luz dorada en dos etapas.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "STAGE LIMITER",
    "M3 3 H21 M4 3 C4 11 7 14 4 21 M20 3 C20 11 17 14 20 21 M9 3 C9 9 7 12 4 15 M15 3 C15 9 17 12 20 15 M9 21 H15",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Curtain, Header::Bare, Panel::Double, 3.0f, false, Layout::Mirrored,
    // face, second face colour, panel, text, accent, warning, alert
    0xff8a0f1d, 0xff8a0f1d, 0xff3b070e, 0xfffff0df, 0xffffcf5a, 0xffe0a030, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::GlassDome, 0xff4b0a12, 0xffffe9ad, Button::Lamp, Readout::Boxed,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Glow, Trace::Line, 4.0f, Meter::Vu, 0xffffe2a0,
    // screen, screen text, trace, alert, secondary traces
    0xff21040a, 0xffffe9d6, 0xffffcf5a, 0xfff0503f, { 0xffff8f6b, 0xff8fd6ff, 0xffe3a6ff, 0xffb7e57f },
    // type size correction (title, body), texture seed
    1.05f, 1.02f, 47
};
} // namespace xazaui
