// XAZA RESONANCE SUPPRESSOR - visual identity: Sónar bajo el mar que localiza y calma resonancias.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "RESONANCE SUPPRESSOR",
    "M12 10 A2 2 0 1 1 11.9 10 M7 7 A7 7 0 0 0 7 17 M17 7 A7 7 0 0 1 17 17 M4 4 A11 11 0 0 0 4 20 M20 4 A11 11 0 0 1 20 20",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Rings, Header::Bare, Panel::Fill, 12.0f, false, Layout::Standard,
    // face, second face colour, panel, text, accent, warning, alert
    0xff052f3a, 0xff052f3a, 0xff0a4250, 0xffe2fbff, 0xff3fe0c8, 0xffe0a030, 0xffec665c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Radar, 0xff04252e, 0xffe2fbff, Button::Pill, Readout::Screen,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Glow, Trace::Glow, 12.0f, Meter::Iris, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff031f27, 0xffd8f6fb, 0xff3fe0c8, 0xfff0503f, { 0xffffb86b, 0xff7fb8ff, 0xffff8fa8, 0xffd6f07a },
    // type size correction (title, body), texture seed
    0.72f, 1.0f, 21
};
} // namespace xazaui
