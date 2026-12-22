// XAZA CHARACTER DRIVE - visual identity: Pedal rosa chicle con cuatro personalidades.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "CHARACTER DRIVE",
    "M5 21 V9 C5 4 19 4 19 9 V21 Z M9 10 A1.5 1.5 0 1 1 8.9 10 M15 10 A1.5 1.5 0 1 1 14.9 10 M9 17 H15",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Enamel, Header::Badge, Panel::Fill, 14.0f, true, Layout::Mirrored,
    // face, second face colour, panel, text, accent, warning, alert
    0xffe8468f, 0xffe8468f, 0xfff26aa8, 0xff16040d, 0xff2a0818, 0xff563d12, 0xff7c2620,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Skirted, 0xfffdf6ee, 0xff2a0818, Button::Push, Readout::Boxed,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Lcd, Trace::Bold, 14.0f, Meter::Ladder, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff2a0818, 0xffffe0ef, 0xffff86bb, 0xfff0503f, { 0xffffe066, 0xff7fe8e0, 0xffc5a2ff, 0xffffa262 },
    // type size correction (title, body), texture seed
    0.92f, 0.96f, 35
};
} // namespace xazaui
