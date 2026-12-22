// XAZA MULTIMODE COMP - visual identity: Hexágono de tres caras, una por modo.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "MULTIMODE COMP",
    "M12 2 L20.7 7 V17 L12 22 L3.3 17 V7 Z M12 12 V2 M12 12 L20.7 17 M12 12 L3.3 17",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::SplitV, Header::Block, Panel::TopRule, 6.0f, false, Layout::Mirrored,
    // face, second face colour, panel, text, accent, warning, alert
    0xff2b1a33, 0xff3a2145, 0xff452a52, 0xfffbf0ff, 0xffffc93c, 0xffe0a030, 0xffea5449,
    // controls: knob, body, mark, buttons, value readouts
    Knob::HexNut, 0xffb9a5c6, 0xff2b1a33, Button::Solid, Readout::Boxed,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Plain, Trace::Dashed, 6.0f, Meter::Iris, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff1f1226, 0xfff4e6fb, 0xffffc93c, 0xfff0503f, { 0xffff7fae, 0xff6fd9d0, 0xffa99bff, 0xffff9a56 },
    // type size correction (title, body), texture seed
    1.0f, 0.98f, 12
};
} // namespace xazaui
