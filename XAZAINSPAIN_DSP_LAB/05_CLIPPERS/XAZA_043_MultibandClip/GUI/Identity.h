// XAZA MULTIBAND CLIP - visual identity: Tijera de tres cortes, turquesa y naranja.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "MULTIBAND CLIP",
    "M6 4 A2.5 2.5 0 1 1 5.9 4 M6 15 A2.5 2.5 0 1 1 5.9 15 M8 8 L21 17 M8 16 L21 7 M13 12 H21",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::SplitV, Header::Bar, Panel::Fill, 2.0f, false, Layout::Turned,
    // face, second face colour, panel, text, accent, warning, alert
    0xff0e6b6b, 0xfff08a24, 0xff122b2e, 0xfff0fbfa, 0xfff7a13f, 0xffe0a030, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Segments, 0xfff0fbfa, 0xff122b2e, Button::Solid, Readout::Screen,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Plain, Trace::Line, 2.0f, Meter::Tower, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff0b1c1f, 0xffe6f7f6, 0xff41d6cd, 0xfff0503f, { 0xfff7a13f, 0xffff6b6b, 0xff8fc0ff, 0xffd5e06a },
    // type size correction (title, body), texture seed
    1.15f, 0.98f, 43
};
} // namespace xazaui
