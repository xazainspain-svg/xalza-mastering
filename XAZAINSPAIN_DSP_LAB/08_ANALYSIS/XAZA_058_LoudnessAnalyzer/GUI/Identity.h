// XAZA LOUDNESS ANALYZER - visual identity: Control de emisión con dígitos ámbar.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "LOUDNESS ANALYZER",
    "M12 3 V21 M8 7 V17 M16 7 V17 M4 10 V14 M20 10 V14",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Flat, Header::Block, Panel::Recess, 2.0f, false, Layout::Mirrored,
    // face, second face colour, panel, text, accent, warning, alert
    0xff16233f, 0xff16233f, 0xff1e2f52, 0xfff2f6ff, 0xffffb000, 0xffe0a030, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Wheel, 0xff3a4d78, 0xffffb000, Button::Lamp, Readout::Screen,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Lcd, Trace::Line, 2.0f, Meter::Digits, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff0b0f08, 0xffffe7b0, 0xffffb000, 0xfff0503f, { 0xffff6a3d, 0xff6fd0ff, 0xff9be36a, 0xffe0a0ff },
    // type size correction (title, body), texture seed
    1.25f, 1.0f, 58
};
} // namespace xazaui
