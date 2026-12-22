// XAZA MULTITRACK TAPE - visual identity: Máquina de 24 pistas en azul acero.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "MULTITRACK TAPE",
    "M2 5 H22 M2 8.5 H22 M2 12 H22 M2 15.5 H22 M2 19 H22 M9 3 V21 M15 3 V21",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::BrushedV, Header::Bar, Panel::Open, 2.0f, true, Layout::Flipped,
    // face, second face colour, panel, text, accent, warning, alert
    0xff4d6272, 0xff4d6272, 0xff4d6272, 0xffffffff, 0xffffd166, 0xffe7b660, 0xfff5ada7,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Reel, 0xffcfd8de, 0xff2a3640, Button::Lamp, Readout::Screen,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Scanlines, Trace::Line, 3.0f, Meter::Ladder, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff15202a, 0xffdfeaf1, 0xff7fe0ff, 0xfff0503f, { 0xffffd166, 0xffff8b6b, 0xffa8e08a, 0xffc9a8ff },
    // type size correction (title, body), texture seed
    1.1f, 1.0f, 36
};
} // namespace xazaui
