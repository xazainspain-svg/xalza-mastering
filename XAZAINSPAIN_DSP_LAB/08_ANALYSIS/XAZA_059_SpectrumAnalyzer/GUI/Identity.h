// XAZA SPECTRUM ANALYZER - visual identity: Analizador de banco beige con tubo azul.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "SPECTRUM ANALYZER",
    "M2 21 H22 M4 18 V14 M7 18 V9 M10 18 V4 M13 18 V11 M16 18 V7 M19 18 V15",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Enamel, Header::Plate, Panel::Outline, 3.0f, true, Layout::Standard,
    // face, second face colour, panel, text, accent, warning, alert
    0xffb9b39f, 0xffb9b39f, 0xffcbc6b5, 0xff25251e, 0xff3c5a62, 0xff835d1c, 0xffb6382f,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Skirted, 0xff4a4a42, 0xffffffff, Button::Push, Readout::Screen,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Scanlines, Trace::Glow, 14.0f, Meter::Dial, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff06141c, 0xffcfeaf5, 0xff5fd8ff, 0xfff0503f, { 0xffffcf5a, 0xffff8f8f, 0xffb5f07a, 0xffcfa8ff },
    // type size correction (title, body), texture seed
    0.7f, 0.92f, 59
};
} // namespace xazaui
