// XAZA TUBE STAGE MS - visual identity: Amplificador de tolex tostado con dos válvulas.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "TUBE STAGE MS",
    "M4 19 H10 M5 16 V8 A2.5 2.5 0 0 1 9 8 V16 Z M14 19 H20 M15 16 V8 A2.5 2.5 0 0 1 19 8 V16 Z M7 12 V9 M17 12 V9",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Weave, Header::Plate, Panel::Recess, 6.0f, true, Layout::Mirrored,
    // face, second face colour, panel, text, accent, warning, alert
    0xffb98a4a, 0xffb98a4a, 0xff3a2616, 0xfffff0d8, 0xffffb547, 0xffe0a030, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::ChickenHead, 0xfff5e9cd, 0xff3a2616, Button::Lamp, Readout::Boxed,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Glow, Trace::Line, 6.0f, Meter::Vu, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff1f1208, 0xfffbe6c6, 0xffffb547, 0xfff0503f, { 0xffff7a52, 0xff9ad9c4, 0xfff0dc7c, 0xffd9a7d8 },
    // type size correction (title, body), texture seed
    1.15f, 1.04f, 30
};
} // namespace xazaui
