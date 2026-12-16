#pragma once

/*  GLSL sources of the Liquid Glass pipeline, written in GLSL 1.20 style.
    juce::OpenGLHelpers::translate*ShaderToV3 converts them when the context
    runs a 3.2 core profile (macOS). All coordinates are physical pixels in
    OpenGL orientation (y up). */

namespace voxwave::shaders
{
static const char* const quadVertex = R"(
attribute vec2 position;
uniform vec4 uQuad;        // x, y, w, h of the quad in px
uniform vec2 uViewport;
void main()
{
    vec2 px = uQuad.xy + position * uQuad.zw;
    gl_Position = vec4 (px / uViewport * 2.0 - 1.0, 0.0, 1.0);
}
)";

//==============================================================================
static const char* const background = R"(
uniform vec2 uViewport;
uniform vec3 uTop;
uniform vec3 uBottom;
uniform vec3 uAccent;
uniform vec3 uSecond;
uniform float uScale;
uniform float uDark;
uniform float uGrid;

float hash (vec2 p) { return fract (sin (dot (p, vec2 (12.9898, 78.233))) * 43758.5453); }

float field (vec2 uv, vec2 centre, float size, vec2 aspect)
{
    vec2 d = (uv - centre) * aspect;
    return exp (-dot (d, d) / size);
}

void main()
{
    vec2 uv = gl_FragCoord.xy / uViewport;
    vec2 aspect = vec2 (uViewport.x / uViewport.y, 1.0);
    vec3 col = mix (uBottom, uTop, uv.y);

    float strength = uDark > 0.5 ? 1.0 : 0.55;
    col += uAccent * field (uv, vec2 (0.16, 0.95), 0.10, aspect) * 0.22 * strength;
    col += uSecond * field (uv, vec2 (0.88, 0.62), 0.14, aspect) * 0.16 * strength;
    col += mix (uAccent, uSecond, 0.5) * field (uv, vec2 (0.42, 0.02), 0.12, aspect) * 0.10 * strength;

    // Fine dot grid: gives the refraction something to bend
    float cell = 22.0 * uScale;
    vec2 g = mod (gl_FragCoord.xy, cell) - 0.5 * cell;
    float dotv = 1.0 - smoothstep (0.55 * uScale, 1.35 * uScale, length (g));
    col += (uDark > 0.5 ? vec3 (1.0) : vec3 (-0.6)) * dotv * uGrid;

    col += (hash (gl_FragCoord.xy) - 0.5) / 255.0;   // dither against banding
    gl_FragColor = vec4 (col, 1.0);
}
)";

//==============================================================================
static const char* const copy = R"(
uniform sampler2D uSource;
uniform vec2 uViewport;
void main()
{
    gl_FragColor = vec4 (texture2D (uSource, gl_FragCoord.xy / uViewport).rgb, 1.0);
}
)";

//==============================================================================
static const char* const glass = R"(
uniform sampler2D uSource;
uniform vec2 uViewport;
uniform vec4 uRect;          // element rectangle (x, y, w, h), px
uniform float uRadius;       // corner radius, px
uniform float uBevel;        // rim width, px
uniform float uRefract;      // max displacement, px
uniform float uChroma;
uniform float uFrost;        // px
uniform float uSpecular;
uniform float uShininess;
uniform float uFresnel;
uniform float uRainbow;
uniform float uShadow;
uniform float uShadowRadius; // px
uniform float uShadowOffset; // px
uniform float uScale;
uniform float uAlpha;
uniform float uDark;
uniform vec4 uTint;          // rgb + amount
uniform vec4 uRim;           // rgb + amount

float sdBox (vec2 p, vec2 b, float r)
{
    vec2 q = abs (p) - b + vec2 (r);
    return length (max (q, 0.0)) + min (max (q.x, q.y), 0.0) - r;
}

vec3 src (vec2 px)
{
    return texture2D (uSource, clamp (px / uViewport, vec2 (0.0005), vec2 (0.9995))).rgb;
}

vec3 frosted (vec2 px)
{
    if (uFrost < 0.3)
        return src (px);
    vec3 c = src (px) * 0.36;
    c += src (px + vec2 ( uFrost, 0.0)) * 0.16;
    c += src (px + vec2 (-uFrost, 0.0)) * 0.16;
    c += src (px + vec2 (0.0,  uFrost)) * 0.16;
    c += src (px + vec2 (0.0, -uFrost)) * 0.16;
    return c;
}

void main()
{
    vec2 frag = gl_FragCoord.xy;
    vec2 halfSize = uRect.zw * 0.5;
    vec2 p = frag - (uRect.xy + halfSize);
    float d = sdBox (p, halfSize, uRadius);

    // Drop shadow outside the element (the light comes from above)
    if (d > 0.5)
    {
        float ds = max (sdBox (p + vec2 (0.0, uShadowOffset), halfSize, uRadius), 0.0);
        float s = uShadowRadius * uShadowRadius * 0.5 + 0.0001;
        gl_FragColor = vec4 (0.0, 0.0, 0.0, uShadow * exp (-ds * ds / s) * uAlpha);
        return;
    }

    // Height field: a rounded rim of width `bevel` rising to a flat top (or a
    // full dome when the bevel reaches the centre)
    float bevel = max (min (uBevel, min (halfSize.x, halfSize.y)), 1.0);
    float t = clamp (-d / bevel, 0.0, 1.0);
    float h = sqrt (max (1.0 - (1.0 - t) * (1.0 - t), 0.0));

    float e = 0.75;
    vec2 grad = vec2 (sdBox (p + vec2 (e, 0.0), halfSize, uRadius) - sdBox (p - vec2 (e, 0.0), halfSize, uRadius),
                      sdBox (p + vec2 (0.0, e), halfSize, uRadius) - sdBox (p - vec2 (0.0, e), halfSize, uRadius));
    float gl = length (grad);
    grad = gl > 0.00001 ? grad / gl : vec2 (0.0);

    float slope = (1.0 - t) / max (h, 0.12);
    vec3 n = normalize (vec3 (grad * slope, 1.0));

    // Refraction: the curved rim bends the view inwards; the dome magnifies a little
    vec2 offset = -n.xy * uRefract - p * (0.06 * h * uRefract / max (halfSize.y, 1.0));
    vec2 base = frag + offset;

    vec3 col;
    if (uChroma > 0.001)
    {
        vec2 ca = n.xy * uRefract * uChroma * 0.45 + vec2 (0.35 * uScale) * uChroma * (1.0 - t);
        col = vec3 (frosted (base + ca).r, frosted (base).g, frosted (base - ca).b);
    }
    else
    {
        col = frosted (base);
    }

    // Glass body tint
    col = mix (col, uTint.rgb, uTint.a);

    // Fresnel: edges reflect a soft sky (brighter towards the top)
    float fres = clamp (pow (1.0 - n.z, 2.0) * uFresnel * 1.6, 0.0, 1.0);
    vec3 sky = mix (uDark > 0.5 ? vec3 (0.42, 0.44, 0.50) : vec3 (0.80, 0.84, 0.92), vec3 (1.0), clamp (0.5 + 0.5 * n.y, 0.0, 1.0));
    col = mix (col, sky, fres * (uDark > 0.5 ? 0.55 : 0.75));

    // Specular highlights from a light at the top left
    vec3 L = normalize (vec3 (-0.45, 0.62, 0.85));
    vec3 H = normalize (L + vec3 (0.0, 0.0, 1.0));
    // Highlights relative to a flat surface: only curved parts facing the light shine
    float ndh = max (dot (n, H), 0.0);
    float broad = uShininess * 0.15 + 2.0;
    float sharpLobe = max (pow (ndh, uShininess) - pow (H.z, uShininess), 0.0);
    float broadLobe = max (pow (ndh, broad) - pow (H.z, broad), 0.0);
    col += vec3 (sharpLobe * 1.1 + broadLobe * 0.25) * uSpecular;

    // Dispersion: faint rainbow along the rim
    float rim = (1.0 - t) * (1.0 - t);
    float outer = rim * rim * (1.0 - t);   // dispersion only right at the edge
    float ang = atan (p.y, p.x);
    vec3 rainbow = 0.5 + 0.5 * cos (ang * 2.0 + vec3 (0.0, 2.094, 4.188));
    col += (rainbow - 0.5) * outer * uRainbow * 0.5;

    // Cut edge: bright hairline on top, darker at the bottom
    float edge = 1.0 - smoothstep (0.0, 1.6 * uScale, -d);
    float top = clamp (p.y / max (halfSize.y, 1.0), -1.0, 1.0);
    col += edge * max (top, 0.0) * (uDark > 0.5 ? 0.38 : 0.55);
    col *= 1.0 - edge * max (-top, 0.0) * 0.22;

    // Accent glow at the rim
    col = mix (col, uRim.rgb, clamp (uRim.a * (edge * 2.0 + rim * 0.6), 0.0, 1.0));

    float alpha = clamp (0.5 - d, 0.0, 1.0) * uAlpha;
    gl_FragColor = vec4 (clamp (col, 0.0, 1.0), alpha);
}
)";
}
