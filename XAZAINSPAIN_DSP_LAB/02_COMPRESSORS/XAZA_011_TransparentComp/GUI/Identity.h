// XAZA TRANSPARENT COMP - visual identity: Cristal esmerilado casi invisible.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "TRANSPARENT COMP",
    "M12 3 A9 9 0 1 1 11.9 3 M8.5 8 A6 6 0 0 1 12 6.6",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Gradient, Header::Bare, Panel::Raised, 18.0f, false, Layout::Standard,
    // face, second face colour, panel, text, accent, warning, alert
    0xfff1f6f8, 0xffd5e3e9, 0xfffbfdfe, 0xff1d3640, 0xff08788f, 0xffb38026, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Orbit, 0xffe3eef2, 0xff08788f, Button::Pill, Readout::Bare,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Plain, Trace::Fine, 18.0f, Meter::Digits, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xffffffff, 0xff23414c, 0xff08788f, 0xfff0503f, { 0xffb8651b, 0xff5a5fc7, 0xffa13d86, 0xffc23b3b },
    // type size correction (title, body), texture seed
    1.0f, 1.0f, 11
};
} // namespace xazaui
