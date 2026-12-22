// XAZA PROTOTYPE EQ - visual identity: Plano técnico: líneas blancas sobre azul cianotipo.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "PROTOTYPE EQ",
    "M3 21 V3 M3 21 H21 M3 8 H11 C15 8 16 13 18 19 M11 6 V10 M9 8 H13",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Grid, Header::Ruled, Panel::Outline, 0.0f, false, Layout::Standard,
    // face, second face colour, panel, text, accent, warning, alert
    0xff143c80, 0xff143c80, 0xff184690, 0xffeaf2ff, 0xffffffff, 0xffe0a030, 0xffef7f76,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Drafted, 0xff143c80, 0xffffffff, Button::Frame, Readout::Bare,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Paper, Trace::Fine, 0.0f, Meter::Digits, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff10336f, 0xffeaf2ff, 0xffffffff, 0xfff0503f, { 0xffffd84d, 0xff8fd0ff, 0xffffa3b5, 0xffa6f0c6 },
    // type size correction (title, body), texture seed
    1.0f, 0.92f, 5
};
} // namespace xazaui
