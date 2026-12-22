// XAZA MULTIBAND COMP - visual identity: Pizarra perforada con arcos por segmentos de cada banda.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "MULTIBAND COMP",
    "M4 4 V20 M9.3 8 V20 M14.6 6 V20 M20 12 V20 M2.5 11 H5.5 M7.8 14 H10.8 M13.1 11 H16.1 M18.5 16 H21.5",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Perforated, Header::Block, Panel::Raised, 5.0f, false, Layout::Flipped,
    // face, second face colour, panel, text, accent, warning, alert
    0xff20262e, 0xff20262e, 0xff2c343e, 0xffeef3f8, 0xff5ad1ff, 0xffe0a030, 0xffe95146,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Segments, 0xff3a4450, 0xffffffff, Button::Lamp, Readout::Screen,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Scanlines, Trace::Line, 4.0f, Meter::Tower, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff141920, 0xffe8eef5, 0xff5ad1ff, 0xfff0503f, { 0xffff8a5c, 0xffffd35c, 0xff9be36a, 0xffc79bff },
    // type size correction (title, body), texture seed
    1.15f, 1.24f, 25
};
} // namespace xazaui
