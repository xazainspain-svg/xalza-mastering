// XAZA MODE LIMITER - visual identity: Cabina de vuelo verde militar con selector.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "MODE LIMITER",
    "M12 2 A10 10 0 1 1 11.9 2 M2 12 H9 L12 15 L15 12 H22 M12 5 V7",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Hammered, Header::Ruled, Panel::Outline, 3.0f, true, Layout::Turned,
    // face, second face colour, panel, text, accent, warning, alert
    0xff4a4f3a, 0xff4a4f3a, 0xff3b3f2e, 0xfff1f0dc, 0xffff9d2e, 0xffe0a030, 0xffec665c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::ChickenHead, 0xffe9e6d0, 0xffff6a1a, Button::Lamp, Readout::Screen,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Plain, Trace::Line, 3.0f, Meter::Dial, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff14160e, 0xffe9ead0, 0xff9df07a, 0xfff0503f, { 0xffffb84a, 0xff7fcfe8, 0xffff8a7a, 0xffd3b2f0 },
    // type size correction (title, body), texture seed
    1.0f, 1.24f, 52
};
} // namespace xazaui
