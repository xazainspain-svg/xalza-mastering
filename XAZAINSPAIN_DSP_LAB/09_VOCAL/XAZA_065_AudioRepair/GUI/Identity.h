// XAZA AUDIO REPAIR - visual identity: Alfombrilla de corte de taller y llave inglesa.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "AUDIO REPAIR",
    "M14.5 3 A5 5 0 0 0 9 9.5 L3 15.5 A2.5 2.5 0 0 0 8 20.5 L14 14.5 A5 5 0 0 0 20.8 8.5 L17.5 11 L14 9.8 L13 6.5 Z",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Grid, Header::Block, Panel::Outline, 3.0f, true, Layout::Standard,
    // face, second face colour, panel, text, accent, warning, alert
    0xff0f5a46, 0xff0f5a46, 0xff136b54, 0xffffffff, 0xffffe24a, 0xffe7b55d, 0xfff4aaa4,
    // controls: knob, body, mark, buttons, value readouts
    Knob::HexNut, 0xffd5d9dc, 0xff0f5a46, Button::Push, Readout::Screen,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Plain, Trace::Line, 3.0f, Meter::Dial, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff07281f, 0xffe2f7ec, 0xffffe24a, 0xfff0503f, { 0xff9fd8ff, 0xffff8f6b, 0xffd2b0ff, 0xff8af0b0 },
    // type size correction (title, body), texture seed
    1.0f, 0.92f, 65
};
} // namespace xazaui
