// XAZA MID SIDE - visual identity: Mitad negro, mitad blanco.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "MID SIDE",
    "M12 3 V21 M9 5 L3 12 L9 19 Z M15 5 L21 12 L15 19 Z",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::SplitV, Header::Bare, Panel::Fill, 0.0f, false, Layout::Mirrored,
    // face, second face colour, panel, text, accent, warning, alert
    0xff0c0c0c, 0xfff1f1f1, 0xff262626, 0xfff4f4f4, 0xffffffff, 0xffe0a030, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Square, 0xfff1f1f1, 0xff0c0c0c, Button::Solid, Readout::Screen,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Plain, Trace::Line, 0.0f, Meter::Dial, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff101010, 0xfff2f2f2, 0xffffffff, 0xfff0503f, { 0xffff4d3d, 0xff5fb0ff, 0xffffd23f, 0xff9be08a },
    // type size correction (title, body), texture seed
    0.9f, 1.0f, 55
};
} // namespace xazaui
