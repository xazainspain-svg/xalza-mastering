// XAZA VOCAL ALIGNER - visual identity: Regla y cinta métrica: todo a la misma línea.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "VOCAL ALIGNER",
    "M4 2 V22 M8 6 H20 M8 12 H16 M8 18 H22 M6 6 H4 M6 12 H4 M6 18 H4",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Hazard, Header::Plain, Panel::Fill, 3.0f, false, Layout::Flipped,
    // face, second face colour, panel, text, accent, warning, alert
    0xff0f7c86, 0xffffd400, 0xff0c6470, 0xffffffff, 0xffffd400, 0xffe5ae4f, 0xfff4a49e,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Wheel, 0xffffd400, 0xff0c3a41, Button::Solid, Readout::Boxed,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Plain, Trace::Line, 3.0f, Meter::Dial, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff062f35, 0xffe2fbfd, 0xffffd400, 0xfff0503f, { 0xffff8a5a, 0xff7fe6f0, 0xffc3b0ff, 0xffa8ea8a },
    // type size correction (title, body), texture seed
    1.0f, 0.98f, 63
};
} // namespace xazaui
