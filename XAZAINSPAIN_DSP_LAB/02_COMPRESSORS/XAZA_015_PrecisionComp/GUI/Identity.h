// XAZA PRECISION COMP - visual identity: Acero cepillado de metrología con aguja roja.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "PRECISION COMP",
    "M12 3 V7 M12 17 V21 M3 12 H7 M17 12 H21 M12 8 A4 4 0 1 1 11.9 8",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::BrushedH, Header::Ruled, Panel::Outline, 2.0f, true, Layout::Turned,
    // face, second face colour, panel, text, accent, warning, alert
    0xffb3b9bf, 0xffb3b9bf, 0xffc6cbd0, 0xff15191d, 0xffb3151f, 0xff86601d, 0xffba3a30,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Machined, 0xffe3e6e9, 0xffb3151f, Button::Frame, Readout::Screen,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Plain, Trace::Line, 2.0f, Meter::Dial, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff11151a, 0xffe5eaef, 0xff4cd3ff, 0xfff0503f, { 0xffffb52e, 0xffff6b6b, 0xffb79bff, 0xff7fe39a },
    // type size correction (title, body), texture seed
    1.0f, 1.0f, 15
};
} // namespace xazaui
