// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#version 440

layout(location = 0) in vec4 vRay;

layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform Sky {
    mat4 inverseViewProjection;
    vec4 zenith;
    vec4 horizon;
    vec4 glow;
    vec4 sunDirection;
    vec4 moonDirection;
    vec4 cloudColor;
    vec4 params;
    vec4 camera;
} sky;

const float sunRadius = 0.9994;
const float moonRadius = 0.045;
const float cloudCell = 40.0;
// The cloud pattern repeats after this many cells (QcSkyRenderer::cloudPeriod = 40 km), its finer
// layer after 2.7 times as many of its own: the renderer wraps camera and drift by that period, so
// they stay small floats however far out the camera is (decision E-883), without a seam.
const float cloudCells = 1000.0;

float hash3(vec3 p)
{
    p = fract(p * 0.3183099 + 0.1);
    p *= 17.0;
    return fract(p.x * p.y * p.z * (p.x + p.y + p.z));
}

// Value noise over cells of size 1 that repeats after `period` cells (a whole number).
float noise2(vec2 p, float period)
{
    vec2 cell = mod(floor(p), period);
    vec2 next = mod(cell + 1.0, period);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash3(vec3(cell, 0.0));
    float b = hash3(vec3(next.x, cell.y, 0.0));
    float c = hash3(vec3(cell.x, next.y, 0.0));
    float d = hash3(vec3(next, 0.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

vec3 dome(vec3 dir)
{
    float up = smoothstep(-0.02, 0.55, dir.y);
    vec3 color = mix(sky.horizon.rgb, sky.zenith.rgb, up);
    // Below the horizon the dome darkens a little (seen from mountains or in the air).
    color *= 1.0 - 0.35 * clamp(-dir.y * 3.0, 0.0, 1.0);
    // Sunrise and sunset light up the sky around the sun near the horizon.
    float towardsSun = max(dot(normalize(vec3(dir.x, 0.0, dir.z)), normalize(vec3(sky.sunDirection.x, 0.0, sky.sunDirection.z))), 0.0);
    color += sky.glow.rgb * pow(towardsSun, 5.0) * (1.0 - smoothstep(0.0, 0.45, abs(dir.y)));
    return color;
}

vec3 addStars(vec3 color, vec3 dir)
{
    if (sky.params.x <= 0.0 || dir.y < -0.05)
        return color;
    // The star field turns with the sun around the north-south axis.
    float c = cos(sky.params.y);
    float s = sin(sky.params.y);
    vec3 turned = vec3(c * dir.x + s * dir.y, -s * dir.x + c * dir.y, dir.z);
    vec3 cell = floor(turned * 180.0);
    float star = hash3(cell);
    if (star < 0.9965)
        return color;
    float brightness = (star - 0.9965) / 0.0035;
    return color + vec3(0.85, 0.88, 1.0) * brightness * sky.params.x * smoothstep(-0.05, 0.15, dir.y);
}

vec3 addSun(vec3 color, vec3 dir)
{
    float facing = dot(dir, sky.sunDirection.xyz);
    // sunDirection.w: extra brightness of the sun in the HDR picture of the realistic mode (decision
    // E-899), so that it blooms; 0 in the classic mode.
    float gain = 1.0 + sky.sunDirection.w;
    color += vec3(1.0, 0.85, 0.6) * pow(max(facing, 0.0), 300.0) * 0.5 * gain;
    float disc = smoothstep(sunRadius - 0.00025, sunRadius, facing);
    return mix(color, vec3(1.0, 0.97, 0.85) * gain, disc);
}

vec3 addMoon(vec3 color, vec3 dir)
{
    vec3 m = sky.moonDirection.xyz;
    if (dot(dir, m) <= 0.0)
        return color;
    vec3 right = normalize(cross(vec3(0.0, 0.0, 1.0), m));
    vec3 up = cross(m, right);
    vec2 local = vec2(dot(dir, right), dot(dir, up)) / moonRadius;
    float r2 = dot(local, local);
    if (r2 >= 1.0)
        return color;

    // A lit sphere: the light comes from behind at new moon and from the viewer at full moon.
    vec3 normal = vec3(local, sqrt(1.0 - r2));
    float angle = 6.2831853 * sky.moonDirection.w;
    vec3 light = vec3(sin(angle), 0.0, -cos(angle));
    float lit = smoothstep(-0.06, 0.06, dot(normal, light));
    float craters = 0.82 + 0.18 * noise2(local * 3.0 + 7.0, cloudCells);
    vec3 moon = mix(vec3(0.07, 0.08, 0.11), vec3(0.96, 0.95, 0.88) * craters, lit);
    float edge = 1.0 - smoothstep(0.9, 1.0, r2);
    // The dark side covers the stars at night; against a bright sky it is not seen (params.x: star
    // visibility), otherwise a half moon at dusk shows as a flat lit oval over a dark one.
    return mix(color, moon, edge * mix(0.35 * sky.params.x, 1.0, lit));
}

vec3 addClouds(vec3 color, vec3 dir)
{
    float height = sky.camera.w - sky.camera.y;
    if (dir.y <= 0.01 || height <= 0.0)
        return color;
    float distance = height / dir.y;
    vec2 point = (sky.camera.xz + dir.xz * distance + sky.params.zw) / cloudCell;
    float density = noise2(point, cloudCells) * 0.65 + noise2(point * 2.7 + 3.1, cloudCells * 2.7) * 0.35;
    // cloudColor.w: how overcast the weather makes the sky (0 fair-weather clouds, 1 closed cover).
    float overcast = sky.cloudColor.w;
    float cover = smoothstep(mix(0.58, 0.12, overcast), mix(0.70, 0.42, overcast), density);
    float fade = 1.0 - smoothstep(mix(300.0, 900.0, overcast), 1200.0, distance);
    return mix(color, sky.cloudColor.rgb, cover * fade * mix(0.85, 0.97, overcast));
}

// The tiles across each face of the end's sky cube and the texels across each tile.
const float voidTiles = 16.0;
const float voidTexels = 16.0;

// The vault of the end (decision E-1186): as the role model's sky box, one small tile of dark
// pixel noise repeated over the six faces of a cube around the camera, the same in every
// direction, without stars and without a pole. The face is the dominant axis of the view ray, the
// tile coordinates the other two components over it. The texels scatter around the horizon colour,
// which is the fog's colour too, so far terrain fades into the sky. params.x is its strength.
vec3 addVoidField(vec3 color, vec3 dir)
{
    if (sky.params.x <= 0.0)
        return color;
    vec3 a = abs(dir);
    vec2 uv = a.x >= a.y && a.x >= a.z ? dir.zy / a.x : (a.y >= a.z ? dir.xz / a.y : dir.xy / a.z);
    // The texel within the tile: the tile repeats, so every face and direction shows the same.
    vec2 texel = mod(floor((uv * 0.5 + 0.5) * voidTiles * voidTexels), voidTexels);
    float fine = hash3(vec3(texel, 3.0));
    float coarse = hash3(vec3(floor(texel / 4.0), 5.0));
    // Mean 1, so the field averages to the horizon colour and the fog meets it.
    float shade = 1.0 + 0.7 * (fine - 0.5) + 0.35 * (coarse - 0.5);
    vec3 field = sky.horizon.rgb * shade;
    return mix(color, field, sky.params.x);
}

void main()
{
    vec3 dir = normalize(vRay.xyz / vRay.w);
    vec3 color = dome(dir);
    // glow.w: 0 for a sky without sun, moon, stars and clouds (the nether's fog, the end's vault;
    // decision E-1003).
    if (sky.glow.w > 0.5) {
        color = addStars(color, dir);
        color = addMoon(color, dir);
        color = addSun(color, dir);
        color = addClouds(color, dir);
    } else {
        color = addVoidField(color, dir);
    }
    fragColor = vec4(color, 1.0);
}
