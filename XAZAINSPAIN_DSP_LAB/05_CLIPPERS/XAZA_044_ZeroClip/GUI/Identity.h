// XAZA ZERO CLIP - visual identity: Blanco y negro absoluto: cero latencia, cero adornos.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "ZERO CLIP",
    "M12 2 C17 2 19 7 19 12 S17 22 12 22 S5 17 5 12 S7 2 12 2 M7 19 L17 5",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Flat, Header::Bare, Panel::Open, 0.0f, false, Layout::Standard,
    // face, second face colour, panel, text, accent, warning, alert
    0xfffafafa, 0xfffafafa, 0xfffafafa, 0xff0a0a0a, 0xff0a0a0a, 0xffaf7d26, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Pie, 0xfffafafa, 0xff0a0a0a, Button::Underline, Readout::Bare,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Plain, Trace::Line, 0.0f, Meter::Digits, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xffffffff, 0xff0a0a0a, 0xff0a0a0a, 0xfff0503f, { 0xffd4001a, 0xff0057d9, 0xff7a7a7a, 0xffc77700 },
    // type size correction (title, body), texture seed
    0.72f, 1.0f, 44
};
} // namespace xazaui
