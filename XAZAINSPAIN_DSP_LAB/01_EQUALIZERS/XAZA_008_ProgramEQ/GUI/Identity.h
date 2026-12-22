// XAZA PROGRAM EQ - visual identity: Burdeos art déco con aluminio torneado.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "PROGRAM EQ",
    "M12 2 V22 M2 12 H22 M5 5 L19 19 M19 5 L5 19 M12 7 A5 5 0 1 1 11.9 7",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Enamel, Header::Ruled, Panel::Double, 3.0f, true, Layout::Mirrored,
    // face, second face colour, panel, text, accent, warning, alert
    0xff6d1226, 0xff6d1226, 0xff7d1a30, 0xfffdeef0, 0xfff0c9a0, 0xffe0a030, 0xffed7066,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Machined, 0xffc9ccd1, 0xff7d1a30, Button::Frame, Readout::Boxed,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Lcd, Trace::Line, 3.0f, Meter::Vu, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff2a0810, 0xfffde6e2, 0xfff6d3a8, 0xfff0503f, { 0xffff8f7d, 0xff9fd4e8, 0xffd9b0f0, 0xffc7e08f },
    // type size correction (title, body), texture seed
    0.95f, 1.04f, 8
};
} // namespace xazaui
