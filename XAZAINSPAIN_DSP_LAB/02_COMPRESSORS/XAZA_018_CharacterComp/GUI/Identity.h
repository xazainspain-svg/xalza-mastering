// XAZA CHARACTER COMP - visual identity: Ladrillo y crema con personalidad de pedal clásico.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "CHARACTER COMP",
    "M5 7 C5 3 19 3 19 7 V12 C19 18 15 21 12 21 S5 18 5 12 Z M8.5 10 H10 M14 10 H15.5 M9 15 Q12 18 15 15",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Enamel, Header::Badge, Panel::Raised, 8.0f, true, Layout::Mirrored,
    // face, second face colour, panel, text, accent, warning, alert
    0xffc8512b, 0xffc8512b, 0xffdc6a42, 0xff040404, 0xff403c34, 0xff4b3510, 0xff68201b,
    // controls: knob, body, mark, buttons, value readouts
    Knob::ChickenHead, 0xff2a1a14, 0xfffff0d0, Button::Lamp, Readout::Screen,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Lcd, Trace::Bold, 8.0f, Meter::Ladder, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff2b130a, 0xffffe9d3, 0xffffb27a, 0xfff0503f, { 0xffffe07a, 0xff8fe0d2, 0xffff9fb8, 0xffb5d66b },
    // type size correction (title, body), texture seed
    1.1f, 1.02f, 18
};
} // namespace xazaui
