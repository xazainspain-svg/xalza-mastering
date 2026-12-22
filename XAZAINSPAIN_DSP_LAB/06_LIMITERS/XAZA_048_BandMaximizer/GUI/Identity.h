// XAZA BAND MAXIMIZER - visual identity: Recreativa de 8 bits: seis columnas al máximo.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "BAND MAXIMIZER",
    "M3 21 V15 H6 V21 M9 21 V10 H12 V21 M15 21 V5 H18 V21 M21 21 V12 M2 21 H22 M13.5 3 V6 M19.5 2 V4",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Flat, Header::Ruled, Panel::Outline, 0.0f, false, Layout::Turned,
    // face, second face colour, panel, text, accent, warning, alert
    0xff2b0a5e, 0xff2b0a5e, 0xff3a1180, 0xfffff7ff, 0xffffe600, 0xffe0a030, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Square, 0xffff2fa0, 0xffffffff, Button::Solid, Readout::Screen,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Scanlines, Trace::Dots, 0.0f, Meter::Tower, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff12032b, 0xfff6e9ff, 0xff38f5c8, 0xfff0503f, { 0xffffe600, 0xffff4fb2, 0xff5fa8ff, 0xffff8a3d },
    // type size correction (title, body), texture seed
    0.62f, 1.03f, 48
};
} // namespace xazaui
