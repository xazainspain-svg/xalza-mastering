// XAZA DUAL STAGE COMP - visual identity: Rojo y negro: dos cuerpos de máquina en serie.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "DUAL STAGE COMP",
    "M3 10 V4 H9 V10 Z M15 20 V14 H21 V20 Z M9 7 H18 V14",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::SplitH, Header::Bar, Panel::Recess, 3.0f, true, Layout::Flipped,
    // face, second face colour, panel, text, accent, warning, alert
    0xffc4231c, 0xff17181a, 0xff232528, 0xfff4f4f4, 0xfff0443b, 0xffe0a030, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Machined, 0xffd3d6da, 0xffc4231c, Button::Push, Readout::Boxed,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Glow, Trace::Line, 4.0f, Meter::Ladder, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff0f1011, 0xffececec, 0xffff5a50, 0xfff0503f, { 0xfff4c542, 0xff6cc5f0, 0xffc9a2f2, 0xff8fdc9a },
    // type size correction (title, body), texture seed
    1.0f, 1.24f, 13
};
} // namespace xazaui
