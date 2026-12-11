# Diseño personalizado (imágenes de ChatGPT u otros)

Deja estos PNG en esta carpeta y recompila. Cualquiera que falte usa el diseño 3D procedural.

| Archivo | Qué es | Tamaño |
|---|---|---|
| `knob_base.png` | El knob visto desde arriba, **sin indicador**. No gira (la luz queda fija). | 1024×1024, fondo transparente |
| `knob_pointer.png` | Solo el indicador, apuntando **hacia arriba (12 en punto)**, mismo encuadre que la base. Es lo que gira. | 1024×1024, fondo transparente |
| `panel_background.png` | Fondo de todo el plugin, sin textos ni knobs. | 1600×900 |
| `knob_filmstrip.png` | (Alternativa avanzada) tira de N fotogramas cuadrados, fotograma 0 = mínimo. `-DXALZA_KNOB_FRAMES=<n>` si no son 128. | 256 px por fotograma |

El arco de valor naranja y la escala se dibujan siempre alrededor, para que el valor se lea bien.

## Ver el resultado antes de compilar

```
build/tests/XalzaUiPreview_artefacts/Release/XalzaUiPreview preview.png assets
```

## Prompts para ChatGPT (pegar tal cual, uno por imagen)

**1. knob_base.png**
> Photorealistic audio mastering plugin knob, perfectly top-down orthographic view, centered, perfectly circular, filling 80% of a 1024x1024 square canvas. Brushed aluminium cap with concentric brushing, dark knurled outer skirt, subtle bevel, soft studio lighting from the top-left, subtle contact shadow. NO pointer, NO indicator line, NO markings, NO text. Transparent background, PNG.

**2. knob_pointer.png**
> On a fully transparent 1024x1024 PNG, draw ONLY a glowing orange (#FF8A3D) indicator line for an audio knob: a short rounded bar pointing straight up from the center, starting at 35% of the radius and ending at 90% of a circle that fills 80% of the canvas. Soft orange glow. Nothing else, no knob, no background, no text.

**3. panel_background.png**
> Premium dark audio plugin background, 1600x900, very dark graphite (#121418) with subtle brushed metal texture, faint vignette, a thin warm orange accent line near the top. Minimal, high-end studio hardware look. NO text, NO logos, NO knobs, NO buttons.

Consejos:
- Si ChatGPT no deja el fondo transparente, pídele: "make the background transparent and export as PNG".
- La base y el indicador deben tener **exactamente el mismo encuadre** (knob centrado, mismo tamaño), si no el indicador no queda centrado.
- Descarga a máxima resolución y renombra los archivos como en la tabla.
