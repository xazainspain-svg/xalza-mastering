// XAZA MULTIBAND IMAGER - visual identity: Prisma que abre la luz en bandas.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "MULTIBAND IMAGER",
    "M12 4 L20 19 H4 Z M1 13 L8.5 11.5 M15 10.5 L23 8 M15.8 12 L23 12 M16.6 13.6 L23 16",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Flat, Header::Bare, Panel::TopRule, 4.0f, false, Layout::Flipped,
    // face, second face colour, panel, text, accent, warning, alert
    0xff0b0d13, 0xff0b0d13, 0xff161a24, 0xfff3f6ff, 0xffffffff, 0xffe0a030, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Drop, 0xff0b0d13, 0xffffffff, Button::Underline, Readout::Bare,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Plain, Trace::Line, 4.0f, Meter::Dial, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff07080d, 0xffeef2ff, 0xffffffff, 0xfff0503f, { 0xffff5c5c, 0xffffd24a, 0xff4fe08f, 0xff5aa0ff },
    // type size correction (title, body), texture seed
    1.0f, 0.96f, 56
};
} // namespace xazaui
