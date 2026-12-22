// XAZA MORPH CLIP - visual identity: Lava líquida que pasa de violeta a naranja.
// Colours are 0xAARRGGBB. See 00_CORE/ui/XazaIdentityTypes.h for the vocabulary.
#pragma once
#include "XazaIdentityTypes.h"

namespace xazaui
{
inline constexpr Identity identity {
    "MORPH CLIP",
    "M12 3 C18 3 21 7 20 12 C19 17 17 21 12 21 S3 18 4 12 C4.6 8 7 8 8 6 S9 3 12 3 M9 12 C10 9 14 9 15 12 S14 16 12 15",
    // faceplate: material, header, panels, corner radius, screws, layout
    Material::Aurora, Header::Bare, Panel::Raised, 24.0f, false, Layout::Flipped,
    // face, second face colour, panel, text, accent, warning, alert
    0xff4b1a8c, 0xffff6a3d, 0xff5a259f, 0xfffff2ec, 0xffffb066, 0xffe0a030, 0xffee7970,
    // controls: knob, body, mark, buttons, value readouts
    Knob::Drop, 0xffffffff, 0xffffb066, Button::Pill, Readout::Bare,
    // displays: texture, trace, corner radius, reduction meter, meter plate
    Screen::Glow, Trace::Bold, 24.0f, Meter::Iris, 0xfff3e3bd,
    // screen, screen text, trace, alert, secondary traces
    0xff2a0d55, 0xffffeade, 0xffffb066, 0xfff0503f, { 0xffff7fb5, 0xff7fe0ff, 0xffc9f07a, 0xffd3b0ff },
    // type size correction (title, body), texture seed
    1.1f, 0.96f, 42
};
} // namespace xazaui
