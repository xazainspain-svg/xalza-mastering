// XAZA TONAL BALANCE - visual identity: Balanza editorial en lavanda y berenjena.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "TONAL BALANCE",
    "M12 3 V21 M7 21 H17 M4 7 H20 M4 7 L1.5 14 H6.5 Z M20 7 L17.5 14 H22.5 Z",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Flat, Header::Ruled, Panel::TopRule, 0.0f, false, Layout::Mirrored,
    // face, second face colour, panel, text, accent, warning, alert
    0xffcfc9dd, 0xffcfc9dd, 0xffe2deec, 0xff2c1f45, 0xff5b2a86, 0xff996d21, 0xffd54237,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Fader, 0xff5b2a86, 0xffffffff, Button::Underline, Readout::Bare,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Paper, Trace::Bold, 0.0f, Meter::Ladder, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xfff8f6fc, 0xff33254d, 0xff5b2a86, 0xffec4f3e, { 0xffb0481c, 0xff176f8c, 0xff2f7d32, 0xffa32052 },
    // type size correction (title, body), texture seed
    1.1f, 1.02f, 22
};
} // namespace xazaui
