// XAZA SPECTRAL DUCKER - visual identity: Amarillo pato sobre azul estanque.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "SPECTRAL DUCKER",
    "M3 13 C5 19 17 20 20 13 C17 13 15 12 14.5 10 A4 4 0 1 0 8 9 C8 11 6 13 3 13 M10.5 6 H10.6 M15 7 L18 8 L14.8 9.4",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::SplitH, Header::Block, Panel::Raised, 16.0f, false, Layout::Mirrored,
    // face, second face colour, panel, text, accent, warning, alert
    0xffffd02e, 0xff2277a8, 0xff2c86ba, 0xff040404, 0xff372f0e, 0xff38280c, 0xff511915,
    // controls: knob, body, mark, buttons, value readouts
    Knob::GlassDome, 0xfffff1a8, 0xffff8a1f, Button::Pill, Readout::Bare,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Horizon, Trace::Bold, 16.0f, Meter::Digits, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff0d3b57, 0xffe6f6ff, 0xffffd93f, 0xfff05645, { 0xffff9a4d, 0xff8fe3ff, 0xffffa8c8, 0xffa8f08f },
    // type size correction (title, body), texture seed
    0.85f, 0.96f, 27
};
} // namespace xazaui
