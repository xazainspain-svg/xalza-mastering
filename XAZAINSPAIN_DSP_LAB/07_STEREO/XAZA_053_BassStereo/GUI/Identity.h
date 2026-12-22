// XAZA BASS STEREO - visual identity: Cono de subgrave moviéndose en la oscuridad.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "BASS STEREO",
    "M12 2 A10 10 0 1 1 11.9 2 M12 6 A6 6 0 1 1 11.9 6 M12 10 A2 2 0 1 1 11.9 10",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Rings, Header::Badge, Panel::Recess, 10.0f, false, Layout::Turned,
    // face, second face colour, panel, text, accent, warning, alert
    0xff1c0508, 0xff1c0508, 0xff2b0a10, 0xffffe9e6, 0xffff4438, 0xffe0a030, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Radar, 0xff120305, 0xffffe9e6, Button::Solid, Readout::Bare,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Glow, Trace::Bold, 10.0f, Meter::Dial, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff0e0204, 0xffffdcd8, 0xffff5a4e, 0xfff0503f, { 0xffffab3d, 0xffb88cff, 0xff5fd0e0, 0xffff8ac0 },
    // type size correction (title, body), texture seed
    0.8f, 1.0f, 53
};
} // namespace xazaui
