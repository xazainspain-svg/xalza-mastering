// XAZA EASY MAXIMIZER - visual identity: Sol: un solo gesto, amable y enorme.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "EASY MAXIMIZER",
    "M12 7 A5 5 0 1 1 11.9 7 M12 1.5 V4 M12 20 V22.5 M1.5 12 H4 M20 12 H22.5 M4.6 4.6 L6.3 6.3 M17.7 17.7 L19.4 19.4 M4.6 19.4 L6.3 17.7 M17.7 6.3 L19.4 4.6",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Flat, Header::Bare, Panel::Fill, 22.0f, false, Layout::Standard,
    // face, second face colour, panel, text, accent, warning, alert
    0xffffc21a, 0xffffc21a, 0xffffd55c, 0xff3b2500, 0xff3b2500, 0xff92681f, 0xffcd4035,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Pie, 0xff3b2500, 0xffffffff, Button::Pill, Readout::Bare,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Plain, Trace::Bold, 22.0f, Meter::Digits, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xfffff7de, 0xff3b2500, 0xffb04a00, 0xffec4f3e, { 0xffa81f3d, 0xff1f6aa5, 0xff2f7d32, 0xff7a3f9c },
    // type size correction (title, body), texture seed
    1.0f, 0.96f, 50
};
} // namespace xazaui
