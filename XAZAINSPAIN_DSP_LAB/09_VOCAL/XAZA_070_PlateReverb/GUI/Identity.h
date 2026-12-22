// XAZA PLATE REVERB - visual identity: Plancha de acero colgada de sus muelles.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "PLATE REVERB",
    "M5 5 H19 V19 H5 Z M2 2 L5 5 M22 2 L19 5 M2 22 L5 19 M22 22 L19 19",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::BrushedV, Header::Plate, Panel::Recess, 1.0f, true, Layout::Turned,
    // face, second face colour, panel, text, accent, warning, alert
    0xffa9b4bd, 0xffa9b4bd, 0xffc4ccd2, 0xff101a22, 0xff1a4c74, 0xff86601d, 0xffba3a30,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Machined, 0xfff0f3f5, 0xff101a22, Button::Push, Readout::Screen,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Plain, Trace::Line, 1.0f, Meter::Dial, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff0c141a, 0xffe0ebf2, 0xff8fd0f5, 0xfff0503f, { 0xfff5c46a, 0xffff8f86, 0xffb8e59a, 0xffcfb0ff },
    // type size correction (title, body), texture seed
    1.0f, 1.0f, 70
};
} // namespace xazaui
