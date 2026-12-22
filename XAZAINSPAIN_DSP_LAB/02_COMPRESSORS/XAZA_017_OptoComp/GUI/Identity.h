// XAZA OPTO COMP - visual identity: Verde botella martillado, bombilla y aguja crema.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "OPTO COMP",
    "M12 3 A6 6 0 0 1 15 14 V17 H9 V14 A6 6 0 0 1 12 3 M10 20 H14 M3 9 H4.5 M19.5 9 H21",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Hammered, Header::Badge, Panel::Fill, 10.0f, true, Layout::Standard,
    // face, second face colour, panel, text, accent, warning, alert
    0xff1f4a34, 0xff1f4a34, 0xff285a41, 0xfff5f1de, 0xfff1d48a, 0xffe0a030, 0xfff18e87,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Fluted, 0xfff2ead0, 0xff1f4a34, Button::Push, Readout::Boxed,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Glow, Trace::Line, 6.0f, Meter::Vu, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff10271b, 0xffeef0d8, 0xfff1d48a, 0xfff0503f, { 0xffff9a6b, 0xff8fd8e8, 0xffc8a8f0, 0xffa5e08a },
    // type size correction (title, body), texture seed
    1.0f, 1.02f, 17
};
} // namespace xazaui
