// XAZA TAPE STAGE - visual identity: Magnetófono setentero: beige, marrón y naranja.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "TAPE STAGE",
    "M7 6 A5 5 0 1 1 6.9 6 M17 6 A5 5 0 1 1 16.9 6 M7 11 H7.1 M17 11 H17.1 M7 16 L10 20 H14 L17 16",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Bands, Header::Bare, Panel::Fill, 4.0f, true, Layout::Standard,
    // face, second face colour, panel, text, accent, warning, alert
    0xffddd2bd, 0xffd95b1e, 0xffeee6d6, 0xff3a2418, 0xffb5420f, 0xff9d7022, 0xffdc4439,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Reel, 0xff4a3226, 0xfffff3dc, Button::Push, Readout::Boxed,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Paper, Trace::Line, 4.0f, Meter::Vu, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xfffbf6ea, 0xff3f281b, 0xffb5420f, 0xffe84d3d, { 0xff2f7a72, 0xffa8791a, 0xff7a3f86, 0xffa32a2a },
    // type size correction (title, body), texture seed
    1.05f, 1.04f, 33
};
} // namespace xazaui
