# VoxWave Liquid Glass

Shared JUCE module with the shader-based Liquid Glass UI used by all VoxWave
plugins (Glue, Master, Flux).

Not translucent panels with a blur: every glass element is rendered by an
OpenGL fragment shader that

- **refracts** what lies behind it through a height field (spherical dome for
  knobs and thumbs, cylinder for fader tracks, rounded slab for panels and
  buttons),
- splits the refraction into R/G/B (**chromatic aberration**) at the rim,
- adds **Fresnel** reflection (edges reflect more than the centre),
- **specular highlights** from a fixed top-left light, only where the surface
  curves towards it,
- a faint **rainbow** dispersion right at the edge,
- a soft **drop shadow**, a bright top hairline and an optional accent rim glow.

## Pipeline

`LiquidGlass` attaches an `OpenGLContext` to the editor and renders, per frame:

1. procedural background (gradient, colour fields, fine dot grid) → texture,
   only when theme or size change;
2. panel layer: panels refract the background → texture, only when panels change;
3. control layer: knobs, faders, buttons refract background + panels → screen.

JUCE then paints the components (text, value arcs, meters) on top.

Measured on a 2019 MacBook Air (Intel UHD 615, 1720×1040 px, 24 glass elements):
~0.3 ms GPU time per frame; with the whole window repainting at 60 Hz the process
used *less* CPU with the shader pipeline (35 %) than with JUCE's software
renderer alone (42 %).

## Usage

```cmake
juce_add_module(modules/voxwave-liquid-glass/voxwave_liquid_glass)
target_link_libraries(MyPlugin PRIVATE voxwave_liquid_glass)
```

```cpp
voxwave::LiquidGlass glass;          // member of the editor
glass.attachTo (*this);              // in the constructor
glass.setTheme (theme, glassAmount); // whenever the theme changes

void paint (juce::Graphics& g) override
{
    if (! glass.isRendering())       // OpenGL unavailable: flat fallback
        glass.paintFallback (g);
}
```

Widgets: `GlassKnob`, `GlassSlider`, `GlassButton`, `GlassPanel`, `GlassDropdown`,
`GlassPresetBar`, `SegmentedSwitch`, `GlassLogo`, `ThemeToggle`. Any component
can get glass with a `voxwave::GlassSurface` member.

## Demo / visual test

```sh
cmake -B build -DJUCE_PATH=/path/to/JUCE
cmake --build build
"build/LiquidGlassDemo_artefacts/Release/Liquid Glass Demo.app/Contents/MacOS/Liquid Glass Demo" --capture out/
"build/LiquidGlassDemo_artefacts/Release/Liquid Glass Demo.app/Contents/MacOS/Liquid Glass Demo" --bench
```

`--capture` renders dark and light mode through OpenGL and writes PNGs;
`--bench` repaints at 60 Hz for 5 s and prints render time and CPU load
(`--nogl` for the software-only comparison). `VOXWAVE_GLASS_PROFILE=1` prints
per-pass GPU timings.

## Licence

MIT
