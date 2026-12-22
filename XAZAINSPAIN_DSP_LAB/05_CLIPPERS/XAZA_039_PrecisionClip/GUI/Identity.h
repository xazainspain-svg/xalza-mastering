// XAZA PRECISION CLIP - visual identity: Osciloscopio de fósforo verde.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "PRECISION CLIP",
    "M2 18 H6 L10 6 H14 L18 18 H22 M8 3 H16",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Flat, Header::Plain, Panel::Outline, 3.0f, false, Layout::Standard,
    // face, second face colour, panel, text, accent, warning, alert
    0xff15191b, 0xff15191b, 0xff1c2124, 0xffdfe9e4, 0xff6cff8f, 0xffe0a030, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Arc, 0xff22292c, 0xffdfe9e4, Button::Frame, Readout::Screen,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Scanlines, Trace::Glow, 10.0f, Meter::Dial, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff07120b, 0xffc8f5d4, 0xff6cff8f, 0xfff0503f, { 0xffffd257, 0xff63d2ff, 0xffd59bff, 0xffff8a63 },
    // type size correction (title, body), texture seed
    1.0f, 0.92f, 39
};
} // namespace xazaui
