// XAZA BAND ENHANCER - visual identity: Rótulo de neón en la noche.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "BAND   ENHANCER",
    "M3 12 H5 M7 7 V17 M10.3 4 V20 M13.7 8 V16 M17 5 V19 M19 12 H21",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Flat, Header::Bare, Panel::Outline, 10.0f, false, Layout::Mirrored,
    // face, second face colour, panel, text, accent, warning, alert
    0xff08080c, 0xff08080c, 0xff111118, 0xfff7f7ff, 0xff00e5ff, 0xffe0a030, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::LedRing, 0xff1a1a24, 0xffff3df2, Button::Frame, Readout::Screen,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Glow, Trace::Glow, 10.0f, Meter::Tower, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff050508, 0xfff0f0ff, 0xff00e5ff, 0xfff0503f, { 0xffff3df2, 0xfffff04a, 0xff7dff6a, 0xffff8a3d },
    // type size correction (title, body), texture seed
    0.95f, 0.98f, 38
};
} // namespace xazaui
