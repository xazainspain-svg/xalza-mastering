// XAZA STEP EQ - visual identity: Consola esmaltada en menta con mandos a pasos.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "STEP EQ",
    "M2 20 H6 V15 H10 V10 H14 V6 H18 V3 H22",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Enamel, Header::Block, Panel::TopRule, 2.0f, true, Layout::Flipped,
    // face, second face colour, panel, text, accent, warning, alert
    0xffbcd6cb, 0xffbcd6cb, 0xffd6e8df, 0xff12302a, 0xff0b6b56, 0xff9d7022, 0xffd94338,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Skirted, 0xff1b2b28, 0xfff4f7f5, Button::Push, Readout::Boxed,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Paper, Trace::Line, 2.0f, Meter::Ladder, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xfff3f8f5, 0xff14332c, 0xff0b6b56, 0xffe84d3d, { 0xffb4541a, 0xff1c5fa8, 0xff8a2f7d, 0xffa3271e },
    // type size correction (title, body), texture seed
    1.0f, 1.0f, 3
};
} // namespace xazaui
