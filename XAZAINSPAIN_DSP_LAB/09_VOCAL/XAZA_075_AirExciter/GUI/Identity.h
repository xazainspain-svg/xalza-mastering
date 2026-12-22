// XAZA AIR EXCITER - visual identity: Destello de champán rosado.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "AIR EXCITER",
    "M12 2 C12.6 9 15 11.4 22 12 C15 12.6 12.6 15 12 22 C11.4 15 9 12.6 2 12 C9 11.4 11.4 9 12 2 M19 2 V6 M17 4 H21",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Gradient, Header::Bare, Panel::Open, 14.0f, false, Layout::Mirrored,
    // face, second face colour, panel, text, accent, warning, alert
    0xfff7e3e6, 0xffe2d2ee, 0xfffbeff1, 0xff46233a, 0xffa8326e, 0xffa87824, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Capped, 0xffffffff, 0xffa8326e, Button::Pill, Readout::Bare,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Glow, Trace::Fine, 14.0f, Meter::Digits, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xfffffafb, 0xff4c2840, 0xffa8326e, 0xfff0503f, { 0xffb26400, 0xff5a4fc0, 0xff1f7f8a, 0xffc23a4a },
    // type size correction (title, body), texture seed
    1.1f, 1.02f, 75
};
} // namespace xazaui
