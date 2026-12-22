// XAZA VOCAL MATCHER - visual identity: Dos perfiles que se miran, rosa y melocotón.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "VOCAL MATCHER",
    "M10 3 C5 3 4 7 4 10 L2 13 H4 V17 H8 V21 M14 3 C19 3 20 7 20 10 L22 13 H20 V17 H16 V21",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::SplitV, Header::Badge, Panel::Raised, 16.0f, false, Layout::Mirrored,
    // face, second face colour, panel, text, accent, warning, alert
    0xfff4a6a0, 0xffc76b98, 0xfffbe3df, 0xff4a1a33, 0xffa02a5e, 0xffa17322, 0xffdc4439,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Tank, 0xffffffff, 0xffa02a5e, Button::Pill, Readout::Bare,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Plain, Trace::Bold, 14.0f, Meter::Dial, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xfffffafa, 0xff4f2038, 0xffa02a5e, 0xfff0503f, { 0xffb55a00, 0xff2a6fa0, 0xff2f7d52, 0xff6a3fa8 },
    // type size correction (title, body), texture seed
    1.1f, 1.02f, 64
};
} // namespace xazaui
