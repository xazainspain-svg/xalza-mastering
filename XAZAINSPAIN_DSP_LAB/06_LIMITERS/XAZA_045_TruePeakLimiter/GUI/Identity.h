// XAZA TRUE PEAK LIMITER - visual identity: Cumbre alpina entre azul y nieve.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "TRUE PEAK LIMITER",
    "M1 20 L8 8 L11 13 L15 4 L23 20 Z M12.6 9.4 L15 11 L17.4 9",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Gradient, Header::Bare, Panel::Fill, 5.0f, false, Layout::Mirrored,
    // face, second face colour, panel, text, accent, warning, alert
    0xff0f4c81, 0xff2a7ab3, 0xff0d3a63, 0xfff2faff, 0xffa8e4ff, 0xffe0a030, 0xffeb5d53,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Capped, 0xfff2faff, 0xff0d3a63, Button::Frame, Readout::Boxed,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Horizon, Trace::Bold, 5.0f, Meter::Ladder, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff0a2b4a, 0xffe4f4ff, 0xffa8e4ff, 0xfff0503f, { 0xffffcf70, 0xffff9090, 0xffc6b3ff, 0xff9ef0c0 },
    // type size correction (title, body), texture seed
    1.0f, 1.0f, 45
};
} // namespace xazaui
