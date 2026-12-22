// XAZA IRON STAGE - visual identity: Hierro fundido martillado y óxido.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "IRON STAGE",
    "M4 4 H20 V8 H16 V16 H20 V20 H4 V16 H8 V8 H4 Z M10.5 10 H13.5 M10.5 12 H13.5 M10.5 14 H13.5",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Hammered, Header::Bare, Panel::Recess, 1.0f, true, Layout::Turned,
    // face, second face colour, panel, text, accent, warning, alert
    0xff34383c, 0xff34383c, 0xff25282b, 0xffece7e0, 0xffd9743a, 0xffe0a030, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::HexNut, 0xff7d848b, 0xff1b1d1f, Button::Push, Readout::Screen,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Plain, Trace::Line, 1.0f, Meter::Dial, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff141618, 0xffe8e2da, 0xffe08a50, 0xfff0503f, { 0xffd8c08a, 0xff88b8d0, 0xffc79a86, 0xff9fc08a },
    // type size correction (title, body), texture seed
    0.9f, 1.24f, 34
};
} // namespace xazaui
