// XAZA TARGET MAXIMIZER - visual identity: Diana: anillos rojo y azul apuntando al LUFS.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "TARGET MAXIMIZER",
    "M12 2 A10 10 0 1 1 11.9 2 M12 7 A5 5 0 1 1 11.9 7 M12 12 L21 3 M12 12 H12.1",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Rings, Header::Badge, Panel::TopRule, 8.0f, false, Layout::Standard,
    // face, second face colour, panel, text, accent, warning, alert
    0xfff2f2ee, 0xfff2f2ee, 0xffffffff, 0xff1b2333, 0xffc9151e, 0xffb38026, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Radar, 0xff1b4fa0, 0xffffffff, Button::Solid, Readout::Boxed,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Plain, Trace::Line, 8.0f, Meter::Iris, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xffffffff, 0xff222c40, 0xffc9151e, 0xfff0503f, { 0xffb07400, 0xff1b4fa0, 0xff2f7d32, 0xff7a2f9c },
    // type size correction (title, body), texture seed
    1.15f, 1.0f, 49
};
} // namespace xazaui
