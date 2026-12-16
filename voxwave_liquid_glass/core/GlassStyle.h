#pragma once

namespace voxwave
{
/** How a glass element looks. All lengths are in logical (unscaled) pixels. */
struct GlassStyle
{
    enum class Shape { roundedRect, circle, capsule };
    enum Layer { panelLayer = 0, controlLayer = 1 };

    Shape shape = Shape::roundedRect;
    int layer = controlLayer;   // panels refract the background, controls refract background + panels

    float cornerRadius = 12.0f;  // roundedRect only
    float bevel = 12.0f;         // width of the curved rim; >= half the size gives a full dome
    float refraction = 10.0f;    // max. displacement of the background in px
    float chromatic = 0.25f;     // RGB split at the rim (0..1)
    float frost = 1.0f;          // blur radius of the refracted background in px
    float tint = 0.08f;          // opacity of the glass tint colour
    float specular = 0.6f;       // highlight from the (fixed, top-left) light
    float shininess = 40.0f;     // highlight sharpness (spheres high, flat panels low)
    float fresnel = 0.35f;       // edge reflection
    float rainbow = 0.35f;       // faint dispersion shimmer at the rim
    float rimGlow = 0.0f;        // accent-coloured edge glow
    float shadow = 0.35f;        // drop shadow opacity
    float shadowRadius = 10.0f;
    float shadowOffset = 3.0f;

    static GlassStyle panel()
    {
        GlassStyle s;
        s.layer = panelLayer;
        s.cornerRadius = 16.0f;
        s.bevel = 18.0f;
        s.refraction = 9.0f;
        s.chromatic = 0.18f;
        s.frost = 2.5f;
        s.tint = 0.07f;
        s.specular = 0.30f;
        s.shininess = 14.0f;
        s.fresnel = 0.22f;
        s.rainbow = 0.25f;
        s.rimGlow = 0.10f;
        s.shadow = 0.30f;
        s.shadowRadius = 18.0f;
        s.shadowOffset = 4.0f;
        return s;
    }

    static GlassStyle knob()
    {
        GlassStyle s;
        s.shape = Shape::circle;
        s.bevel = 1000.0f;           // full spherical dome
        s.refraction = 13.0f;
        s.chromatic = 0.40f;
        s.frost = 0.6f;
        s.tint = 0.10f;
        s.specular = 0.95f;
        s.fresnel = 0.45f;
        s.rainbow = 0.30f;
        s.shininess = 90.0f;
        s.shadow = 0.45f;
        s.shadowRadius = 8.0f;
        s.shadowOffset = 3.0f;
        return s;
    }

    static GlassStyle button()
    {
        GlassStyle s;
        s.cornerRadius = 8.0f;
        s.bevel = 7.0f;
        s.refraction = 6.0f;
        s.chromatic = 0.25f;
        s.frost = 1.2f;
        s.tint = 0.10f;
        s.specular = 0.45f;
        s.fresnel = 0.30f;
        s.rainbow = 0.30f;
        s.shadow = 0.30f;
        s.shadowRadius = 6.0f;
        s.shadowOffset = 2.0f;
        return s;
    }

    /** Fader track: a glass cylinder along the long axis. */
    static GlassStyle sliderTrack()
    {
        GlassStyle s;
        s.shape = Shape::capsule;
        s.bevel = 1000.0f;
        s.refraction = 8.0f;
        s.chromatic = 0.30f;
        s.frost = 1.0f;
        s.tint = 0.08f;
        s.specular = 0.55f;
        s.shininess = 60.0f;
        s.fresnel = 0.35f;
        s.rainbow = 0.25f;
        s.shadow = 0.25f;
        s.shadowRadius = 6.0f;
        s.shadowOffset = 1.5f;
        return s;
    }

    static GlassStyle thumb()
    {
        auto s = knob();
        s.refraction = 7.0f;
        s.shadow = 0.5f;
        s.shadowRadius = 5.0f;
        s.shadowOffset = 2.0f;
        return s;
    }
};

/** Dynamic state of one glass element, animated by its owner. */
struct GlassState
{
    float hover = 0.0f;     // 0..1
    float pressed = 0.0f;   // 0..1: flatter glass
    float active = 0.0f;    // 0..1: accent tint
    float alpha = 1.0f;     // overall opacity
};
}
