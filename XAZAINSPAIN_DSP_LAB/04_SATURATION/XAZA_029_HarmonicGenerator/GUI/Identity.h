// XAZA HARMONIC GENERATOR - visual identity: Bobina de cobre y plasma violeta.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "HARMONIC GENERATOR",
    "M12 2 V8 M12 16 V22 M9 8 H15 L13 12 L15 16 H9 L11 12 Z M4 6 L7 9 M20 6 L17 9 M4 18 L7 15 M20 18 L17 15",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Aurora, Header::Block, Panel::Brackets, 2.0f, false, Layout::Standard,
    // face, second face colour, panel, text, accent, warning, alert
    0xff150b26, 0xff7a1fd1, 0xff20123a, 0xfff5ecff, 0xffe07bff, 0xffe0a030, 0xffe8483c,
    // controls: knob, body, mark, buttons, value readouts
    Knob::HexNut, 0xffc77b46, 0xff160b28, Button::Lamp, Readout::Screen,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Glow, Trace::Glow, 3.0f, Meter::Digits, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff0c0618, 0xffefe2ff, 0xffe07bff, 0xfff0503f, { 0xffffa95c, 0xff66e0ff, 0xffff7fa6, 0xffa6f08a },
    // type size correction (title, body), texture seed
    0.82f, 0.98f, 29
};
} // namespace xazaui
