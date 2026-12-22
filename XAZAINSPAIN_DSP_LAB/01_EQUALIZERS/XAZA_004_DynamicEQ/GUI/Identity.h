// XAZA DYNAMIC EQ - visual identity: Naranja eléctrico que late sobre azul marino.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "DYNAMIC EQ",
    "M2 17 H6 L10 5 L14 20 L17 11 L19 14 H22",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Gradient, Header::Badge, Panel::Raised, 10.0f, false, Layout::Mirrored,
    // face, second face colour, panel, text, accent, warning, alert
    0xff0e2036, 0xff06131f, 0xff17304c, 0xffeaf3fb, 0xffff7a2f, 0xffe0a030, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Drop, 0xffffffff, 0xffff7a2f, Button::Solid, Readout::Bare,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Horizon, Trace::Bold, 10.0f, Meter::Tower, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff0a1826, 0xffdcebf7, 0xffff8a45, 0xfff0503f, { 0xffffd23f, 0xff5cc8ff, 0xfff28be0, 0xff7be0a0 },
    // type size correction (title, body), texture seed
    1.15f, 0.98f, 4
};
} // namespace xazaui
