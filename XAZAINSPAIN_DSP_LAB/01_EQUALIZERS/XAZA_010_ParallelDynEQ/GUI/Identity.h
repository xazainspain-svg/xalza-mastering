// XAZA PARALLEL DYN EQ - visual identity: Negro tejido con magenta y lima en anillos de LED.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "PARALLEL DYN EQ",
    "M4 12 L8 4 V20 L4 12 M20 12 L16 4 V20 L20 12 M10 9 H14 M10 15 H14",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Weave, Header::Badge, Panel::Brackets, 0.0f, false, Layout::Mirrored,
    // face, second face colour, panel, text, accent, warning, alert
    0xff120d16, 0xff120d16, 0xff1e1624, 0xfff6ecff, 0xffff3fa4, 0xffe0a030, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::LedRing, 0xff2b2033, 0xffc6ff3d, Button::Lamp, Readout::Screen,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Scanlines, Trace::Dots, 2.0f, Meter::Tower, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff0b070e, 0xfff3e6ff, 0xffc6ff3d, 0xfff0503f, { 0xffff5cb3, 0xff58d8ff, 0xffffb347, 0xffb48cff },
    // type size correction (title, body), texture seed
    0.9f, 0.98f, 10
};
} // namespace xazaui
