// XAZA MONITOR CALIBRATOR - visual identity: Micrófono de medida sobre papel milimetrado.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "MONITOR CALIBRATOR",
    "M12 2 V14 M10 4 H14 M9 14 H15 L13.5 22 H10.5 Z M4 6 A10 10 0 0 0 4 16 M20 6 A10 10 0 0 1 20 16",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Grid, Header::Badge, Panel::Outline, 4.0f, false, Layout::Turned,
    // face, second face colour, panel, text, accent, warning, alert
    0xfff4f6f8, 0xfff4f6f8, 0xffffffff, 0xff1c2a3a, 0xffd0021b, 0xffb38026, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Drafted, 0xffffffff, 0xffd0021b, Button::Frame, Readout::Boxed,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Paper, Trace::Line, 4.0f, Meter::Dial, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xffffffff, 0xff24344a, 0xffd0021b, 0xfff0503f, { 0xffb06a00, 0xff1560a8, 0xff2e7d4f, 0xff7a3fa0 },
    // type size correction (title, body), texture seed
    1.0f, 0.92f, 60
};
} // namespace xazaui
