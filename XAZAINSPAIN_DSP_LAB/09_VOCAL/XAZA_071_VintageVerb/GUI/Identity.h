// XAZA VINTAGE VERB - visual identity: Digital de los ochenta: rejilla negra y LED rojo.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "VINTAGE VERB",
    "M3 4 H21 V20 H3 Z M7 8 V16 M7 8 H10 M7 12 H10 M7 16 H10 M14 8 H17 V12 H14 V16 H17",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Perforated, Header::Block, Panel::Fill, 1.0f, true, Layout::Flipped,
    // face, second face colour, panel, text, accent, warning, alert
    0xff1c1c1f, 0xff1c1c1f, 0xff29292d, 0xffefece4, 0xffff2a1f, 0xffe0a030, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Fader, 0xff3a3a40, 0xffff2a1f, Button::Lamp, Readout::Screen,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Lcd, Trace::Dots, 2.0f, Meter::Dial, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff160403, 0xffffdcd6, 0xffff4a3d, 0xfff0503f, { 0xffffb13d, 0xffff8ab0, 0xffffd9a0, 0xffc9a0ff },
    // type size correction (title, body), texture seed
    0.8f, 1.03f, 71
};
} // namespace xazaui
