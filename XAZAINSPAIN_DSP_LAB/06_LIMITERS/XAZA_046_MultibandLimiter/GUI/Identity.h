// XAZA MULTIBAND LIMITER - visual identity: Muro de ladrillo de verdad.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "MULTIBAND LIMITER",
    "M2 5 H22 V10 H2 Z M2 10 V15 H22 V10 M2 15 V20 H22 V15 M12 5 V10 M7 10 V15 M17 10 V15 M12 15 V20",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Bricks, Header::Plate, Panel::Raised, 2.0f, false, Layout::Flipped,
    // face, second face colour, panel, text, accent, warning, alert
    0xff9c4330, 0xff9c4330, 0xff74301f, 0xfffff1e6, 0xfff3e4cf, 0xffe0a030, 0xffee766d,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Square, 0xfff3e4cf, 0xff74301f, Button::Push, Readout::Boxed,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Plain, Trace::Line, 2.0f, Meter::Tower, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff2c120b, 0xffffe9da, 0xffffd3a3, 0xfff0503f, { 0xffff8a5c, 0xff8fd4e0, 0xffd8b0f0, 0xffb9d977 },
    // type size correction (title, body), texture seed
    0.86f, 1.04f, 46
};
} // namespace xazaui
