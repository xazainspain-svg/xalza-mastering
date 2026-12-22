// XAZA DE-ESSER - visual identity: Oliva sinuoso con una serpiente en S.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "DE-ESSER",
    "M18 5 C15 2 6 2 6 7.5 S18 11 18 16.5 S9 22 5.5 18.5 M18 5 L21 3.5 M18 5 L21 6.5",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Contours, Header::Bare, Panel::Outline, 7.0f, false, Layout::Flipped,
    // face, second face colour, panel, text, accent, warning, alert
    0xff2d3320, 0xff2d3320, 0xff3a4229, 0xfff3f5e2, 0xffd8e36a, 0xffe0a030, 0xffec6a60,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Wheel, 0xff58633c, 0xfff3f5e2, Button::Frame, Readout::Screen,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Plain, Trace::Line, 7.0f, Meter::Ladder, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff1c2113, 0xffeef1da, 0xffd8e36a, 0xfff0503f, { 0xffff9b5e, 0xff7fd6d8, 0xfff29ac0, 0xffffd65e },
    // type size correction (title, body), texture seed
    1.0f, 1.02f, 26
};
} // namespace xazaui
