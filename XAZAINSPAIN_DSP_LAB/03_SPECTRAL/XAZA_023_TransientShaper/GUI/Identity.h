// XAZA TRANSIENT SHAPER - visual identity: Golpe de cómic: rojo, blanco y tinta negra.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "TRANSIENT SHAPER",
    "M12 1 L14.5 8 L22 5 L17 12 L23 17 L15 16.5 L12 23 L9 16.5 L1 17 L7 12 L2 5 L9.5 8 Z",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Rays, Header::Bar, Panel::Fill, 0.0f, false, Layout::Flipped,
    // face, second face colour, panel, text, accent, warning, alert
    0xffffffff, 0xffffd9d4, 0xffffffff, 0xff1a0f0f, 0xffe3221b, 0xffb38026, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Pie, 0xff1a0f0f, 0xffffffff, Button::Solid, Readout::Screen,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Plain, Trace::Bold, 0.0f, Meter::Tower, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff1a0f0f, 0xffffecea, 0xffff5146, 0xfff0503f, { 0xffffc531, 0xff5fc8ff, 0xffff9ad6, 0xffa5e35a },
    // type size correction (title, body), texture seed
    0.85f, 1.24f, 23
};
} // namespace xazaui
