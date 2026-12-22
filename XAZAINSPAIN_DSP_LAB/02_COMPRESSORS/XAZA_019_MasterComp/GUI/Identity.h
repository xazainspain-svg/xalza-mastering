// XAZA MASTER COMP - visual identity: Azul medianoche y oro, serifa de sala de mastering.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "MASTER COMP",
    "M3 18 L5 7 L9.5 12 L12 5 L14.5 12 L19 7 L21 18 Z M4 21 H20",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Gradient, Header::Plate, Panel::Double, 2.0f, false, Layout::Turned,
    // face, second face colour, panel, text, accent, warning, alert
    0xff101a33, 0xff0a1122, 0xff18243f, 0xfff3ead4, 0xffd6b15e, 0xffe0a030, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Capped, 0xff0d1528, 0xfff6e3b0, Button::Frame, Readout::Boxed,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Plain, Trace::Fine, 2.0f, Meter::Vu, 0xfff0e2c0,
    // screen, screen text, trace, alert, secondary traces
    0xff0b1224, 0xfff1e6cc, 0xffe4c274, 0xfff0503f, { 0xffe98f7a, 0xff86bff0, 0xffb7a2ec, 0xff90d6ae },
    // type size correction (title, body), texture seed
    1.0f, 1.02f, 19
};
} // namespace xazaui
