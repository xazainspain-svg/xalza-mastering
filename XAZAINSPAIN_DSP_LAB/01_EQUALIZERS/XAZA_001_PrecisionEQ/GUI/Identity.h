// XAZA PRECISION EQ - visual identity: Instrumento de laboratorio grafito y verde: el original de la casa.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "PRECISION EQ",
    "M2 14 H6 C9 14 9 5 12 5 C15 5 15 14 18 14 H22 M12 18 V21 M5 18 V20 M19 18 V20",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Flat, Header::Plain, Panel::Fill, 4.0f, false, Layout::Standard,
    // face, second face colour, panel, text, accent, warning, alert
    0xff1b1e21, 0xff1b1e21, 0xff24282c, 0xffe2e6e9, 0xff2fd67b, 0xffe0a030, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Arc, 0xff2e3337, 0xffe2e6e9, Button::Frame, Readout::Boxed,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Plain, Trace::Line, 4.0f, Meter::Dial, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff16191c, 0xffd9dee2, 0xff2fd67b, 0xfff0503f, { 0xffe0b341, 0xff4fb3e8, 0xffc77de8, 0xffe8834f },
    // type size correction (title, body), texture seed
    1.0f, 1.0f, 1
};
} // namespace xazaui
