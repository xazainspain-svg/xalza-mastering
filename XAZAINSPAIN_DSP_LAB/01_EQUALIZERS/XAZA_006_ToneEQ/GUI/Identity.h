// XAZA TONE EQ - visual identity: Nogal, latón y crema como un equipo de alta fidelidad.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "TONE EQ",
    "M6 20 V4 M12 20 V4 M18 20 V4 M3.5 9 H8.5 M9.5 15 H14.5 M15.5 7 H20.5",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Wood, Header::Plate, Panel::Double, 5.0f, true, Layout::Flipped,
    // face, second face colour, panel, text, accent, warning, alert
    0xff7a4522, 0xff2c1c12, 0xff3a2517, 0xfff6e8d2, 0xffd9a94e, 0xffe0a030, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Capped, 0xfff0dfbd, 0xff3a2010, Button::Push, Readout::Boxed,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Glow, Trace::Bold, 6.0f, Meter::Vu, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff21140b, 0xfff3e2c5, 0xfff0b95a, 0xfff0503f, { 0xff8fd0a4, 0xffe8805a, 0xff8cc3e6, 0xffd99ad0 },
    // type size correction (title, body), texture seed
    0.86f, 1.04f, 6
};
} // namespace xazaui
