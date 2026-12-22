// XAZA LOUDNESS CURVE - visual identity: Globo coral que se infla.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "LOUDNESS CURVE",
    "M12 2 A7 8 0 1 1 11.9 2 M12 18 L10.5 20 H13.5 Z M12 20 C10 21.5 14 22 12 23.5",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Gradient, Header::Bare, Panel::Raised, 26.0f, false, Layout::Turned,
    // face, second face colour, panel, text, accent, warning, alert
    0xffff9a76, 0xffff5f7a, 0xffffb39a, 0xff3f0d1c, 0xff7a1030, 0xff835d1c, 0xffb2372e,
    // controls: knob, body, mark, buttons, value readouts
    Knob::GlassDome, 0xffffffff, 0xff7a1030, Button::Pill, Readout::Bare,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Horizon, Trace::Bold, 22.0f, Meter::Digits, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff4a1022, 0xffffe8e2, 0xffffb199, 0xfff0503f, { 0xffffe07f, 0xff8fe3f0, 0xffe3b0ff, 0xffb8ec94 },
    // type size correction (title, body), texture seed
    0.8f, 0.96f, 37
};
} // namespace xazaui
