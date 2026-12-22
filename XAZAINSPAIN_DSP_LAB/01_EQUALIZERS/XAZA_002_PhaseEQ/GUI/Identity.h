// XAZA PHASE EQ - visual identity: Dos ondas en contrafase sobre violeta nocturno.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "PHASE EQ",
    "M1 12 C4 3 8 3 12 12 S20 21 23 12 M1 12 C4 21 8 21 12 12 S20 3 23 12",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Aurora, Header::Bare, Panel::Fill, 14.0f, false, Layout::Standard,
    // face, second face colour, panel, text, accent, warning, alert
    0xff1a1440, 0xff5b2fb8, 0xff251c55, 0xffefeaff, 0xffb69cff, 0xffe0a030, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Orbit, 0xff382c78, 0xffffffff, Button::Pill, Readout::Bare,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Glow, Trace::Glow, 14.0f, Meter::Iris, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff120d2e, 0xffe6e0ff, 0xffb69cff, 0xfff0503f, { 0xffff9ad5, 0xff6fe3ff, 0xffffd479, 0xff8affc1 },
    // type size correction (title, body), texture seed
    0.7f, 1.0f, 2
};
} // namespace xazaui
