// XAZA MULTIBAND SATURATOR - visual identity: Brasa: cada banda se pone al rojo.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "MULTIBAND SATURATOR",
    "M12 2 C14 7 19 9 19 15 A7 7 0 0 1 5 15 C5 12 7 11 7.5 8 C9.5 9 10 10.5 10 12 C12 10 12.5 6 12 2",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Gradient, Header::Bare, Panel::TopRule, 0.0f, false, Layout::Flipped,
    // face, second face colour, panel, text, accent, warning, alert
    0xff3a0d0a, 0xff0f0506, 0xff2a0f0d, 0xffffeadf, 0xffff6a2b, 0xffe0a030, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Segments, 0xff1c0908, 0xffffd27a, Button::Solid, Readout::Bare,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Horizon, Trace::Bold, 0.0f, Meter::Tower, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff150605, 0xffffe6d9, 0xffff7a3a, 0xfff0503f, { 0xffffc33f, 0xffff4f6d, 0xffd58aff, 0xff6fd0ff },
    // type size correction (title, body), texture seed
    1.0f, 1.24f, 31
};
} // namespace xazaui
