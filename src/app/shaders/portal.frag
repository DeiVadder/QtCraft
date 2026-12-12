// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#version 440

// The End's portals (end portal, end gateway; decisions E-1545 to E-1548), after the role model:
// nearly black, several layers of turquoise and blue stars that lie deeper and deeper behind the
// surface, so they shift against each other as the view moves (parallax), drift slowly round in
// circles, twinkle, and fade to black towards the portal's rims. Drawn opaque after the cut-out
// faces with block.vert built with QC_PORTAL (block_portal.vert.qsb), in both render modes.

// The outputs of block.vert, all declared: Direct3D matches the stages' interfaces by register.
layout(location = 0) in vec2 vTexCoord;
layout(location = 1) in vec3 vLight;
layout(location = 2) in float vDistance;
layout(location = 3) in float vCutout;
layout(location = 4) in vec3 vPosition;
layout(location = 5) in vec2 vNextTexCoord;
layout(location = 6) in float vBlend;
// The edges that border no portal (QcChunkMesher, decision E-1546): bit 2 a + 1 for the edge
// towards +a, bit 2 a towards -a, for the world axes a in the face's plane, as a byte.
layout(location = 7) in float vShade;
// The place in the world, its section's corner modulo cellPeriod (block.vert with QC_PORTAL).
layout(location = 8) in vec3 vCell;

layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform Frame {
    mat4 viewProjection;
    vec4 cameraPosition;
    vec4 fogColor;
    vec4 params;
    vec4 extra;
    vec4 atlas;
    // y: the gain of light sources (above 1 in the realistic mode, so the stars bloom there);
    // w: the time in seconds, wrapped every periodSeconds (QcGlint::seconds).
    vec4 animation;
    // Unused here, declared as in block.vert: the stages of a pipeline declare the identical block
    // (QRhi's GL backend makes it a struct uniform that must match across stages; test_frame_uniforms).
    vec4 drawCamera;
    vec4 lights[16];
} frame;

// The world coordinates repeat after this many blocks (block.vert): every star layer has a whole
// number of cells in it, so the stars do not jump where the coordinates wrap.
const float cellPeriod = 1024.0;
// The time starts over after this many seconds (QcGlint::periodSeconds): drift and twinkle turn a
// whole number of times in it, so the start over does not show.
const float periodSeconds = 64.0;
const float tau = 6.2831853;

// Star layers, the first nearest to the surface; each lies `layerStep` blocks deeper than the one
// before and has `firstDensity` + i more cells per block.
const int layerCount = 7;
const float firstDepth = 0.35;
const float layerStep = 0.8;
const float firstDensity = 3.0;
// Looking along the surface, the layers would slide without limit: the slope is held here.
const float flattest = 0.22;
// How far from a rim the face is fully bright, in blocks (decision E-1546).
const float rimWidth = 0.42;

// The colours of the depth and of the stars (decision E-1547).
const vec3 depthColour = vec3(0.004, 0.012, 0.018);
const vec3 hazeColour = vec3(0.010, 0.050, 0.060);
const vec3 turquoise = vec3(0.22, 0.88, 0.80);
const vec3 seaGreen = vec3(0.16, 0.62, 0.52);
const vec3 blue = vec3(0.22, 0.42, 0.95);
const vec3 paleBlue = vec3(0.60, 0.80, 1.00);

// Three values in [0, 1) for a cell (no sine: exact enough for cells up to a few thousand).
vec3 hash3(vec2 p)
{
    vec3 q = fract(vec3(p.xyx) * vec3(0.1031, 0.1030, 0.0973));
    q += dot(q, q.yxz + 33.33);
    return fract((q.xxy + q.yzz) * q.zyx);
}

// Smooth noise in [0, 1) with `period` cells, for the faint haze of the deepest layer.
float haze(vec2 p, float period)
{
    vec2 cell = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash3(mod(cell, period)).x;
    float b = hash3(mod(cell + vec2(1.0, 0.0), period)).x;
    float c = hash3(mod(cell + vec2(0.0, 1.0), period)).x;
    float d = hash3(mod(cell + vec2(1.0, 1.0), period)).x;
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

// The axis of the face's normal, turned towards the camera; faces are axis-aligned, so the
// derivatives only have to pick the axis.
vec3 faceNormal(vec3 stepX, vec3 stepY)
{
    vec3 n = abs(cross(stepX, stepY));
    vec3 axis = n.x >= n.y && n.x >= n.z ? vec3(1.0, 0.0, 0.0) : (n.y >= n.z ? vec3(0.0, 1.0, 0.0) : vec3(0.0, 0.0, 1.0));
    return dot(axis, vPosition) > 0.0 ? -axis : axis;
}

// Dark towards the edges of the face that border no portal (decision E-1546).
float rimShade(vec3 n)
{
    float bits = floor(vShade * 255.0 + 0.5);
    vec3 local = fract(vCell);
    float shade = 1.0;
    for (int axis = 0; axis < 3; ++axis) {
        float inPlane = 1.0 - abs(n[axis]);
        float low = mod(floor(bits / exp2(float(2 * axis))), 2.0) * inPlane;
        float high = mod(floor(bits / exp2(float(2 * axis + 1))), 2.0) * inPlane;
        shade *= mix(1.0, smoothstep(0.0, rimWidth, local[axis]), low);
        shade *= mix(1.0, smoothstep(0.0, rimWidth, 1.0 - local[axis]), high);
    }
    return shade;
}

// One layer of stars at `p` (in its cells, `period` of them before it repeats): at most one square
// speck per cell, in `share` of the cells, softened over `blur` cells; rgb its colour times its
// brightness.
vec3 starLayer(vec2 p, float period, float share, float blur, float seconds)
{
    vec2 cell = floor(p);
    vec3 h = hash3(mod(cell, period));
    vec2 offset = abs(fract(p) - (0.25 + 0.5 * h.xy));
    float presence = step(h.z, share);
    float size = 0.05 + 0.09 * h.z / share;
    float shape = 1.0 - smoothstep(size - blur, size + blur, max(offset.x, offset.y));
    // Twinkling: a whole number of beats per period, each star at its own phase.
    float beat = 0.65 + 0.35 * sin(tau * (seconds * 6.0 / periodSeconds + h.x + h.y));
    float hue = fract(h.x * 13.7 + h.y * 5.3);
    vec3 colour = hue < 0.35 ? mix(turquoise, seaGreen, hue / 0.35)
                             : (hue < 0.8 ? mix(blue, turquoise, (hue - 0.35) / 0.45) : mix(paleBlue, vec3(1.0), (hue - 0.8) * 2.0));
    return colour * (shape * presence * beat);
}

void main()
{
    // Derivatives first, in uniform control flow.
    vec3 stepX = dFdx(vPosition);
    vec3 stepY = dFdy(vPosition);
    vec3 n = faceNormal(stepX, stepY);
    vec3 alongA = abs(n.x) > 0.5 ? vec3(0.0, 0.0, 1.0) : vec3(1.0, 0.0, 0.0);
    vec3 alongB = abs(n.y) > 0.5 ? vec3(0.0, 0.0, 1.0) : vec3(0.0, 1.0, 0.0);
    vec3 view = normalize(vPosition);
    float facing = max(-dot(view, n), 0.0);
    // Blocks travelled along the view per block of depth behind the surface.
    vec3 slope = view / max(facing, flattest);
    float seconds = frame.animation.w;

    vec3 stars = vec3(0.0);
    for (int i = 0; i < layerCount; ++i) {
        float layer = float(i);
        vec3 q = vCell + slope * (firstDepth + layerStep * layer);
        float density = firstDensity + layer;
        // Slow circles, alternately round and back, a whole number of turns per period.
        float turn = tau * (seconds / periodSeconds * (mod(layer, 2.0) < 0.5 ? 1.0 : -1.0) + layer * 0.37);
        vec2 drift = (0.6 + 0.25 * layer) * vec2(cos(turn), sin(turn));
        vec2 p = (vec2(dot(q, alongA), dot(q, alongB)) + drift + layer * 17.0) * density;
        float blur = 0.5 * length(fwidth(p));
        float share = 0.22 - 0.015 * layer;
        float brightness = 1.15 - 0.11 * layer;
        stars += brightness * starLayer(p, cellPeriod * density, share, blur, seconds);
    }

    // A faint haze far behind the stars, drifting with the deepest layer.
    vec3 deep = vCell + slope * (firstDepth + layerStep * float(layerCount));
    float mist = haze(vec2(dot(deep, alongA), dot(deep, alongB)) * 0.5, cellPeriod * 0.5);
    // Keeps every input of block.vert in the interface (none changes the picture visibly).
    float kept = (vTexCoord.x + vNextTexCoord.y + vLight.x + vCutout + vBlend) * 1e-6;
    vec3 colour = depthColour + hazeColour * mist * mist + kept + stars * frame.animation.y;
    // Darker looking along the surface and towards the rims (decision E-1546).
    colour *= mix(0.3, 1.0, smoothstep(0.0, 0.6, facing)) * rimShade(n);

    float fog = clamp((vDistance - frame.params.x) / max(frame.params.y - frame.params.x, 0.001), 0.0, 1.0);
    fragColor = vec4(mix(colour, frame.fogColor.rgb, fog), 1.0);
}
