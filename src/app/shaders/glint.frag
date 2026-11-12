// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#version 440

// The glint of enchanted items (decision E-1270), as in the reference: a purple shimmer of soft
// streaks that wander slowly across the item, blended over the triangles the entity or hand
// pipeline drew just before (QcEntityMesh::glintIndices). It does not follow the light (it shows in the
// dark too) and fades with the fog. Both modes and every texture pack draw it alike: the streaks
// are measured in atlas cells, not texels.

#ifdef QC_ICON
// Built as item_glint.frag for the item icons of the screens (ItemGlint.qml, a ShaderEffect over
// the icon): one icon is one atlas cell, the icon's alpha masks the shimmer.
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    // ItemGlint::seconds
    float seconds;
};

layout(binding = 1) uniform sampler2D source;
#else
// The outputs of entity.vert and hand.vert (also their _shadow variants, whose further outputs
// follow these), declared in the same order as entity.frag so that every backend links them.
layout(location = 0) in vec2 vTexCoord;
layout(location = 1) in vec3 vLight;
layout(location = 2) in float vDistance;
layout(location = 3) in vec4 vTint;

layout(location = 0) out vec4 fragColor;

// The vertex stages' block (entity.vert, hand.vert); the stages of a pipeline declare it
// identically (test_frame_uniforms).
layout(std140, binding = 0) uniform Frame {
    mat4 viewProjection;
    vec4 cameraPosition;
    vec4 fogColor;
    // x: fog start, y: fog end
    vec4 params;
    vec4 extra;
    // x, y: the atlas's grid of cells
    vec4 atlas;
    // w: the glint's time in seconds (QcGlint::seconds), wrapped where it starts over
    vec4 animation;
    vec4 drawCamera;
    vec4 lights[16];
} frame;

layout(binding = 1) uniform sampler2D atlas;
#endif

// The colour of the shimmer at its brightest, the reference's purple.
const vec3 glintColour = vec3(0.50, 0.25, 0.80);
// How far apart the streaks are, in atlas cells.
const float streakWidth = 0.6;
// The noise repeats after this many streaks, so the streaks are where they were when the time
// starts over (QcGlint::periodSeconds: each layer has moved a whole number of repeats by then).
const float repeat = 16.0;

// `x` modulo `m` for whole numbers `x` (0 to 255) and `m`: offset by half a unit, so that a
// division a little off at mediump precision (GLSL ES, the icons) still finds the right multiple.
float wrap(float x, float m)
{
    return x - m * floor((x + 0.5) / m);
}

// A random value from 0 to 1 for each whole `n`, repeating after `repeat`: a cubic polynomial
// modulo 17 in whole numbers below 256, exact at mediump precision, where the usual
// fract(sin(n) * 43758.5) loses every digit.
float hash(float n)
{
    float k = wrap(n, repeat);
    float q = wrap(k * k, 17.0);
    float r = wrap(q * k, 17.0);
    return wrap(r + 7.0 * q + 5.0 * k + 4.0, 17.0) / 16.0;
}

// Smooth noise along one line, one value per unit, repeating after `repeat` units.
float noise(float x)
{
    float i = floor(x);
    float f = fract(x);
    f = f * f * (3.0 - 2.0 * f);
    return mix(hash(i), hash(i + 1.0), f);
}

// One layer of streaks across `cell` (atlas cells), turned by `angle` radians, moved `shift`
// streaks along.
float streaks(vec2 cell, float angle, float shift)
{
    vec2 across = vec2(cos(angle), sin(angle));
    float along = dot(cell, across) / streakWidth + shift;
    // Mostly dark with a few bright bands, a little uneven along each band.
    float band = noise(along) * 0.8 + noise(along * 2.0 + 7.0) * 0.2;
    return smoothstep(0.3, 0.9, band);
}

// The brightness of the shimmer at `cell` (atlas cells) at `time` (seconds): a faint sheen over
// the whole item and two layers of streaks crossing at a shallow angle, as the reference's two
// passes, half a streak a second one way, a whole one the other.
float shine(vec2 cell, float time)
{
    return 0.3 + 1.2 * (streaks(cell, 0.35, time * 0.5) + streaks(cell, -0.9, -time) * 0.7);
}

// The colour blended over the item (premultiplied: the item keeps 1 - alpha of its own colour):
// it turns the item a little towards the purple, so the glint shows on bright items too, and adds
// the streaks' light on top. The tint stays weak (at most 0.18) so the item keeps its colour and
// the streaks dominate, as in the reference (decision E-1275).
vec4 glinted(float strength)
{
    float cover = min(0.25 * strength, 0.18);
    // The streaks' light is scaled so that bright items keep their colour (decision E-1275).
    return vec4(glintColour * strength * 0.45, cover);
}

#ifdef QC_ICON
void main()
{
    float alpha = texture(source, qt_TexCoord0).a;
    // On the icon's drawn pixels only.
    float strength = shine(qt_TexCoord0, seconds) * step(0.1, alpha) * qt_Opacity;
    fragColor = glinted(strength);
}
#else
void main()
{
    vec4 texel = texture(atlas, vTexCoord);
    // The alpha test of entity.frag: the glint lies only on drawn texels.
    if (texel.a < 0.1)
        discard;

    float fog = clamp((vDistance - frame.params.x) / max(frame.params.y - frame.params.x, 0.001), 0.0, 1.0);
    // The red flash of a hurt (the tint's alpha) dims it, as the colour below it turns red.
    float strength = shine(vTexCoord * frame.atlas.xy, frame.animation.w) * (1.0 - fog) * mix(0.5, 1.0, vTint.a);
    fragColor = glinted(strength);
}
#endif
