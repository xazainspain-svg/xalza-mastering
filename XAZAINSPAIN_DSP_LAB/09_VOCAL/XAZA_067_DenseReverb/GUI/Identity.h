// XAZA DENSE REVERB - visual identity: Niebla espesa con curvas de nivel.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "DENSE REVERB",
    "M5 9 A4 4 0 0 1 12 6 A4.5 4.5 0 0 1 20 9.5 A3 3 0 0 1 19 15 H6 A3 3 0 0 1 5 9 M4 18 H17 M8 21 H21",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Contours, Header::Bare, Panel::Fill, 8.0f, false, Layout::Flipped,
    // face, second face colour, panel, text, accent, warning, alert
    0xff56616b, 0xff56616b, 0xff3d4750, 0xfff4f8fb, 0xffc3dbe8, 0xffe0a030, 0xffee7970,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Radar, 0xff2d353c, 0xfff4f8fb, Button::Underline, Readout::Bare,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Horizon, Trace::Bold, 8.0f, Meter::Dial, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff20272d, 0xffe8f1f6, 0xffc3dbe8, 0xfff0503f, { 0xfff2c38a, 0xff8fc8e8, 0xffe3a8b8, 0xffb5d9a0 },
    // type size correction (title, body), texture seed
    1.1f, 1.0f, 67
};
} // namespace xazaui
