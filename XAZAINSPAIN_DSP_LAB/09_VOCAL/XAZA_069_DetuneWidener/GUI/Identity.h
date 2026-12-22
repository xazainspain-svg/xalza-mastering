// XAZA DETUNE WIDENER - visual identity: Agua doble: aguamarina y lila.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "DETUNE WIDENER",
    "M2 8 C5 4 8 4 11 8 S17 12 22 7 M2 13 C5 9 8 9 11 13 S17 17 22 12 M2 18 C5 14 8 14 11 18 S17 22 22 17",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Aurora, Header::Badge, Panel::Outline, 18.0f, false, Layout::Flipped,
    // face, second face colour, panel, text, accent, warning, alert
    0xff0b4f7a, 0xff8a4fd6, 0xff0f5f8c, 0xffffffff, 0xff8ff5e6, 0xffe4ad4c, 0xfff4a49e,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Drop, 0xff083a5a, 0xff8ff5e6, Button::Pill, Readout::Bare,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Horizon, Trace::Double, 18.0f, Meter::Dial, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff062c47, 0xffe2f8ff, 0xff8ff5e6, 0xfff0503f, { 0xffffb0e0, 0xffa8b8ff, 0xffffe08a, 0xffff9a8a },
    // type size correction (title, body), texture seed
    1.15f, 1.02f, 69
};
} // namespace xazaui
