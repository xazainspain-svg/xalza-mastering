// XAZA TUBE OPTO COMP - visual identity: Rejilla caliente con válvulas que se encienden al girar.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "TUBE OPTO COMP",
    "M8 21 H16 M9 21 V18 H15 V21 M7 18 V9 A5 5 0 0 1 17 9 V18 Z M10 14 V10 H14 V14",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Perforated, Header::Plate, Panel::Recess, 8.0f, true, Layout::Mirrored,
    // face, second face colour, panel, text, accent, warning, alert
    0xff3b2415, 0xff3b2415, 0xff2a190e, 0xfffbe9cf, 0xffffa638, 0xffe0a030, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::GlassDome, 0xff4a2a14, 0xffffe2a8, Button::Lamp, Readout::Screen,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Glow, Trace::Glow, 10.0f, Meter::Vu, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff1a0e06, 0xfffbe3c0, 0xffffab45, 0xfff0503f, { 0xffff7043, 0xff9fd8c2, 0xfff2d06b, 0xffd8a0c8 },
    // type size correction (title, body), texture seed
    1.0f, 1.04f, 14
};
} // namespace xazaui
