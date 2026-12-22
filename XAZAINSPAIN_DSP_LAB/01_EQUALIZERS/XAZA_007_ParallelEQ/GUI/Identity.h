// XAZA PARALLEL EQ - visual identity: Coral y petróleo partidos en dos con faders en paralelo.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "PARALLEL EQ",
    "M3 6 H21 M3 12 H8 C10 12 10 9 12 9 S14 12 16 12 H21 M3 18 H21",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::SplitH, Header::Bare, Panel::Open, 0.0f, false, Layout::Turned,
    // face, second face colour, panel, text, accent, warning, alert
    0xffff6f59, 0xff0f4c4a, 0xff125855, 0xfff3fffc, 0xffff8f7a, 0xffe0a030, 0xfff08b84,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Fader, 0xfff3fffc, 0xffff6f59, Button::Underline, Readout::Bare,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Plain, Trace::Double, 0.0f, Meter::Ladder, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff0a3937, 0xffe4fffa, 0xffff8f7a, 0xfff0503f, { 0xffffe07a, 0xff7fe8dc, 0xffc9b6ff, 0xff9be38b },
    // type size correction (title, body), texture seed
    0.74f, 1.0f, 7
};
} // namespace xazaui
