// XAZA CURVE CLIP - visual identity: Plantilla de curvas francesas en papel verde.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "CURVE CLIP",
    "M3 20 C5 6 12 3 20 4 M20 4 C20 11 14 13 11 13 M11 13 C8 14 7 18 9 21 M15 7 A1.4 1.4 0 1 1 14.9 7",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Grid, Header::Ruled, Panel::Open, 0.0f, false, Layout::Mirrored,
    // face, second face colour, panel, text, accent, warning, alert
    0xffdff0e4, 0xffdff0e4, 0xffdff0e4, 0xff14432d, 0xff12784a, 0xffa47523, 0xffe0463a,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Drafted, 0xffdff0e4, 0xff14432d, Button::Underline, Readout::Bare,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Paper, Trace::Fine, 0.0f, Meter::Ladder, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xfff7fdf8, 0xff174a32, 0xff12784a, 0xfff0503f, { 0xffb2531a, 0xff2563a8, 0xff8a3a86, 0xffa62c2c },
    // type size correction (title, body), texture seed
    1.1f, 0.92f, 41
};
} // namespace xazaui
