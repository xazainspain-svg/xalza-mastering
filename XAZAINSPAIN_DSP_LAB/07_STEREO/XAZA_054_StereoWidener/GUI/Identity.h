// XAZA STEREO WIDENER - visual identity: Atardecer panorámico.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "STEREO WIDENER",
    "M1 16 H23 M6 16 A6 6 0 0 1 18 16 M4 20 H20 M8 23 H16 M12 5 V7 M3 9 L5 10.4 M21 9 L19 10.4",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Gradient, Header::Bare, Panel::Open, 0.0f, false, Layout::Standard,
    // face, second face colour, panel, text, accent, warning, alert
    0xff2a1b5e, 0xfff0653a, 0xff3a2160, 0xfffff0e3, 0xffffc27a, 0xffe0a030, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Orbit, 0xff2a1748, 0xffffe4bd, Button::Underline, Readout::Bare,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Horizon, Trace::Fine, 0.0f, Meter::Dial, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff1c1140, 0xffffe9da, 0xffffc27a, 0xfff0503f, { 0xffff7e79, 0xff8fc7ff, 0xffe6a8ff, 0xffb5e6a0 },
    // type size correction (title, body), texture seed
    1.15f, 1.0f, 54
};
} // namespace xazaui
