// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#version 440

layout(location = 0) in vec2 vTexCoord;
layout(location = 1) in vec3 vLight;
layout(location = 2) in float vDistance;
layout(location = 3) in float vCutout;
// Position relative to the camera (decision E-883), for the footprint where atlas coordinates
// jump between faces.
layout(location = 4) in vec3 vPosition;
// Animated textures (decision E-878): the next frame and the share of it, the same over a face.
layout(location = 5) in vec2 vNextTexCoord;
layout(location = 6) in float vBlend;
// Face shading and ambient occlusion of the vertex (block.vert).
layout(location = 7) in float vShade;
#ifdef QC_SHADOWS
// The parts of vLight and the face's normal (block.vert).
layout(location = 8) in vec4 vLightParts;
layout(location = 9) in vec3 vNormal;
#endif

layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform Frame {
    mat4 viewProjection;
    vec4 cameraPosition;
    vec4 fogColor;
    vec4 params;
    vec4 extra;
    // x, y: the atlas's grid of cells, z: pixels per cell at its largest level, w: most samples
    // along a slanted footprint
    vec4 atlas;
    vec4 animation;
    // Unused here, declared as in block.vert: the stages of a pipeline declare the identical block
    // (QRhi's GL backend makes it a struct uniform that must match across stages; test_frame_uniforms).
    vec4 drawCamera;
    // The moving lights of the realistic mode (decision E-902), the first animation.z of them: xyz
    // relative to the camera, w the level (0..15) plus 16 times the colour (0 warm, 1 glow).
    vec4 lights[16];
} frame;

layout(binding = 1) uniform sampler2D atlas;

// The moving lights (decision E-902), as QcMovingLights::brightness: one level less per block,
// counted from the cell in front of the surface at `p` (relative to the camera) facing `n`, as
// block light reaches a face from the air in front of it; a light more than a block behind the
// surface's plane does not reach it. The brightest one by colour wins, like block light.
const vec3 warmLight = vec3(1.0, 0.86, 0.66);
const vec3 glowLight = vec3(0.78, 1.0, 0.42);

vec3 movingLight(vec3 p, vec3 n, int count)
{
    vec3 sum = vec3(0.0);
    vec3 front = p + 0.5 * n;
    for (int i = 0; i < 16; ++i) {
        if (i >= count)
            break;
        vec4 light = frame.lights[i];
        float colour = floor(light.w / 16.0);
        float level = light.w - 16.0 * colour;
        float facing = clamp(dot(n, light.xyz - p) + 1.0, 0.0, 1.0);
        float brightness = clamp((level - length(light.xyz - front)) / 15.0, 0.0, 1.0) * facing;
        sum = max(sum, brightness * (colour > 0.5 ? glowLight : warmLight));
    }
    return sum;
}

#ifdef QC_SHADOWS
// The sun shadows of the realistic mode (decision E-903), the same code in block.frag and entity.frag.
layout(std140, binding = 3) uniform Shadow {
    // Per cascade: positions relative to the camera into the coordinates of its tile (x, y in
    // 0..1) and the depth stored in the map (QcShadowCascades::textureMatrix).
    mat4 cascades[3];
    // Per cascade: x how far a point moves along its normal, y towards the light before the
    // lookup (blocks), against acne on the faces that cast the shadow.
    vec4 offsets[3];
    // xyz: towards the light, w: the shadows' strength (0: none).
    vec4 toLight;
    // rgb: the light's colour on lit surfaces, w: the share of the sky light left in a shadow.
    vec4 litTint;
    // rgb: the colour of the sky's fill in a shadow, w: the cascade count.
    vec4 shadowTint;
    // x, y: one texel of the map in texture coordinates, z: one texel of a tile, w: lookups per
    // pixel (1, 4 or 9).
    vec4 texel;
    // x, y: the distance from the camera where the shadows begin and end to fade out.
    vec4 fade;
    // The material maps (decision E-908): x 1 while they are bound, y 1 for the moving lights'
    // highlights, z the strength of the relief, w of the highlights and reflections.
    vec4 material;
    // xyz: towards the light without steps (decision E-960), for how a face turns to it (facing,
    // relief, highlights); toLight, in steps, is the direction of the map and its lookups.
    vec4 sun;
} shadow;

layout(binding = 4) uniform sampler2DShadow shadowMap;

// Hardware-compared lookups around `uv`, each a bilinear 2 x 2 texel filter: 1 alone, 4 half a
// texel apart (a 3 x 3 texel tent), 9 a texel apart (4 x 4 texels).
float shadowFiltered(vec2 uv, float depth)
{
    vec2 step = shadow.texel.xy;
    if (shadow.texel.w < 1.5)
        return texture(shadowMap, vec3(uv, depth));
    if (shadow.texel.w < 4.5) {
        float sum = texture(shadowMap, vec3(uv + vec2(-0.5, -0.5) * step, depth));
        sum += texture(shadowMap, vec3(uv + vec2(0.5, -0.5) * step, depth));
        sum += texture(shadowMap, vec3(uv + vec2(-0.5, 0.5) * step, depth));
        sum += texture(shadowMap, vec3(uv + vec2(0.5, 0.5) * step, depth));
        return 0.25 * sum;
    }
    float sum = 0.0;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x)
            sum += texture(shadowMap, vec3(uv + vec2(float(x), float(y)) * step, depth));
    }
    return sum / 9.0;
}

// How much of the light reaches `p` (relative to the camera, `distance` from it) on a surface
// facing `n` (zero when it has no normal): from the first cascade whose tile holds it, faded out
// towards the last tile's edge and the end of the shadow distance; 1 outside every cascade.
float sunVisibility(vec3 p, vec3 n, float distance)
{
    int count = int(shadow.shadowTint.w + 0.5);
    float margin = 2.5 * shadow.texel.z;
    for (int i = 0; i < 3; ++i) {
        if (i >= count)
            break;
        // Without a normal (plants, entities) the whole offset goes towards the light.
        float towards = dot(n, n) > 0.5 ? shadow.offsets[i].y : shadow.offsets[i].x;
        vec3 q = p + n * shadow.offsets[i].x + shadow.toLight.xyz * towards;
        vec4 s = shadow.cascades[i] * vec4(q, 1.0);
        vec2 inside = min(s.xy, 1.0 - s.xy);
        float edge = min(inside.x, inside.y);
        if (edge < margin)
            continue;
        float lit = shadowFiltered(vec2((s.x + float(i)) / float(count), s.y), clamp(s.z, 0.0, 1.0));
        if (i == count - 1)
            lit = mix(1.0, lit, smoothstep(margin, 0.08, edge));
        return mix(lit, 1.0, smoothstep(shadow.fade.x, shadow.fade.y, distance));
    }
    return 1.0;
}

// The colour the sky light of a surface takes: lit where the light reaches it and the surface faces
// it, the shadow's share of the sky light in the shadow's fill colour elsewhere, blended by the
// shadows' strength (white without shadows: the classic light).
vec3 skyColour(vec3 p, vec3 n, float distance)
{
    float strength = shadow.toLight.w;
    if (strength <= 0.0)
        return vec3(1.0);
    float facing = dot(n, n) > 0.5 ? smoothstep(0.0, 0.1, dot(n, shadow.sun.xyz)) : 1.0;
    float lit = facing > 0.0 ? facing * sunVisibility(p, n, distance) : 0.0;
    vec3 shaded = mix(shadow.shadowTint.rgb * shadow.litTint.w, shadow.litTint.rgb, lit);
    return mix(vec3(1.0), shaded, strength);
}

// The light of the vertex (vLight) from its parts, with the sky light coloured by skyColour();
// the floor and the block light do not change.
vec3 shadowedLight(vec4 parts, vec3 colour)
{
    vec3 sky = max(parts.y * colour, vec3(parts.z));
    return parts.x * max(sky, parts.w * warmLight);
}

#endif

// Upper bound of the sample loop (frame.atlas.w is at most this): a constant bound the compiler
// can unroll.
const int maxSamples = 8;
// A cell is 10 units: a gutter of 1, the tile of 8, a gutter of 1 (QcAtlasLayout); the last mip
// level whose tiles do not mix with their neighbours has 10 pixels per cell.
const float gutterShare = 0.1;
const float tileShare = 0.8;
const float lastCellPixels = 10.0;

// Takes the alpha of a minified texel from up to `alphaBias` levels further down (at most one per
// level of minification), for a calmer cut-out edge (decision E-724); `lod` is the texel's level.
vec4 calmCutout(vec4 texel, vec2 uv, float lod, float alphaBias, float lastLevel)
{
    if (alphaBias > 0.0 && lod > 0.0)
        texel.a = textureLod(atlas, uv, min(lod + alphaBias * min(lod, 1.0), lastLevel)).a;
    return texel;
}

// The atlas filtered along the pixel's footprint (decision E-721): QRhi has no anisotropic
// samplers, so where a surface is seen at a flat angle the shader takes several samples along the
// long side of the footprint, at the mip level of its short side, and averages them. The count is
// a power of two below the ratio of the long side to the short one (1 below a ratio of 2), at most
// frame.atlas.w; a footprint of at most one texel (near surfaces) takes one sample of level 0,
// frame.atlas.w = 1 (the setting "Off") is the plain mip-mapped lookup of the full chain: cheapest,
// with the rings on far grass and without the calmer leaf edges.
// Samples wrap within the tile (neighbouring faces repeat it) and the level never goes past the
// last one whose tiles do not mix, so far away grass does not pick up the colours of other tiles.
// A face shows one tile, so atlas coordinates that change by more than a tile between neighbouring
// pixels come from two faces (a cube edge, distant faces side by side): there the level follows the
// distance in the world between the pixels (`worldStep`), with one sample.
// Every lookup takes its level or its derivatives (`dx`, `dy`: of the atlas coordinates along the
// screen axes) from the caller, which computes them in uniform control flow: the second lookup of
// a blended face runs only on some pixels of a 2 x 2 quad (decision E-878).
vec4 sampleAtlas(vec2 uv, vec2 dx, vec2 dy, float worldStep, float alphaBias)
{
    if (frame.atlas.w < 1.5)
        return textureGrad(atlas, uv, dx, dy);

    vec2 grid = frame.atlas.xy;
    vec2 pixels = grid * frame.atlas.z;
    vec2 texelsX = dx * pixels;
    vec2 texelsY = dy * pixels;
    float squareX = dot(texelsX, texelsX);
    float squareY = dot(texelsY, texelsY);
    if (max(squareX, squareY) <= 1.0)
        return textureLod(atlas, uv, 0.0);

    float tilePixels = frame.atlas.z * tileShare;
    float lastLevel = log2(max(frame.atlas.z / lastCellPixels, 1.0));
    float majorSquare = max(squareX, squareY);
    if (majorSquare > tilePixels * tilePixels) {
        float edgeLod = clamp(log2(max(worldStep * tilePixels, 1.0)), 0.0, lastLevel);
        return calmCutout(textureLod(atlas, uv, edgeLod), uv, edgeLod, alphaBias, lastLevel);
    }

    // Logarithms of the squares halved: no square roots.
    float majorLog = 0.5 * log2(majorSquare);
    float ratioLog = majorLog - 0.5 * log2(max(min(squareX, squareY), 1e-8));
    float samplesLog = min(floor(ratioLog), log2(frame.atlas.w));
    float lod = clamp(majorLog - samplesLog, 0.0, lastLevel);
    if (samplesLog < 0.5)
        return calmCutout(textureLod(atlas, uv, lod), uv, lod, alphaBias, lastLevel);

    // Along the axis in tile units: the samples wrap with fract() within [0, 1) of the tile.
    int count = int(exp2(samplesLog) + 0.5);
    vec2 axis = (squareX >= squareY ? dx : dy) * grid / tileShare;
    vec2 cell = floor(uv * grid);
    vec2 inTile = (uv * grid - cell - gutterShare) / tileShare;
    vec2 first = inTile - axis * (0.5 - 0.5 / float(count));
    vec2 step = axis / float(count);
    vec4 sum = vec4(0.0);
    for (int i = 0; i < maxSamples; ++i) {
        if (i >= count)
            break;
        vec2 p = fract(first + step * float(i));
        sum += textureLod(atlas, (cell + gutterShare + p * tileShare) / grid, lod);
    }
    return calmCutout(sum / float(count), uv, lod, alphaBias, lastLevel);
}

#ifdef QC_SHADOWS
// The material maps (decision E-908), labPBR-encoded like the texture packs' (QcMaterialSynthesizer):
// normal map xy the tangent-space normal (y up in the picture), z the material's occlusion;
// specular map r the perceptual smoothness, g F0 * 255 or a metal code, b porosity, a emission.
// Declared and first read after the atlas and the shadow map (SPIRV-Cross numbers the textures
// for Metal in the order the source first reads them): every receiver's shader then has the shadow
// map at texture 0 and the atlas at 1 like entity.frag, and these after them (decision E-903).
layout(binding = 5) uniform sampler2D normalMap;
layout(binding = 6) uniform sampler2D specularMap;

// `x` normalised, `fallback` for a zero vector (normalize() of it is NaN).
vec3 safeNormalize(vec3 x, vec3 fallback)
{
    float square = dot(x, x);
    return square > 1e-12 ? x * inversesqrt(square) : fallback;
}

struct Surface
{
    vec3 normal;
    float occlusion;
    float roughness;
    vec3 f0;
    float metal;
    float emission;
};

// F0 of labPBR's hardcoded metals 230..237 (iron, gold, aluminium, chrome, copper, lead, platinum,
// silver); 255 takes the texture's colour.
vec3 metalF0(float code, vec3 albedo)
{
    if (code > 254.5)
        return albedo;
    const vec3 metals[8] = vec3[8](vec3(0.56, 0.57, 0.58), vec3(1.0, 0.71, 0.29), vec3(0.91, 0.92, 0.92), vec3(0.55, 0.56, 0.55),
                                   vec3(0.95, 0.64, 0.54), vec3(0.63, 0.63, 0.64), vec3(0.67, 0.64, 0.58), vec3(0.95, 0.93, 0.88));
    return metals[clamp(int(code - 229.5), 0, 7)];
}

// The surface at `uv` facing `n` (the face's normal, towards the camera) with the atlas
// coordinates' derivatives `dx`, `dy` and the position's `stepX`, `stepY`: the normal from the
// map in the frame the derivatives give (no tangents in the vertex), at the level of the pixel's
// footprint, never past the last level whose tiles do not mix.
Surface surfaceAt(vec2 uv, vec2 dx, vec2 dy, vec3 stepX, vec3 stepY, vec3 n, vec3 albedo)
{
    // The maps' tiles are at most 128 pixels (QcMaterialAtlas::maxTileSize): 160 per cell.
    float cellPixels = min(frame.atlas.z, 160.0);
    vec2 pixels = frame.atlas.xy * cellPixels;
    float footprint = max(length(dx * pixels), length(dy * pixels));
    // 10 pixels per cell at the last level whose tiles do not mix (lastCellPixels below).
    float lod = clamp(log2(max(footprint, 1.0)), 0.0, log2(max(cellPixels / 10.0, 1.0)));
    vec4 normalTexel = textureLod(normalMap, uv, lod);
    vec4 specularTexel = textureLod(specularMap, uv, lod);
    // An animated face blends the maps into the next frame's as its colour (decision E-1425), so
    // its light of its own changes as smoothly as the picture.
    // The maps have the colour atlas's layout, so the next frame's cell is vNextTexCoord's.
    if (vBlend > 0.0) {
        normalTexel = mix(normalTexel, textureLod(normalMap, vNextTexCoord, lod), vBlend);
        specularTexel = mix(specularTexel, textureLod(specularMap, vNextTexCoord, lod), vBlend);
    }

    Surface surface;
    vec2 xy = (normalTexel.xy * 2.0 - 1.0) * shadow.material.z;
    vec3 tangentNormal = vec3(xy, sqrt(max(1.0 - dot(xy, xy), 0.0)));
    vec3 across = cross(stepY, n);
    vec3 along = cross(n, stepX);
    // The frame carries the sign of dot(n, stepX x stepY): it flips with the backend's y direction of
    // the framebuffer and on back faces (glass, ice), so it is turned back into n's handedness.
    float handedness = dot(n, cross(stepX, stepY)) < 0.0 ? -1.0 : 1.0;
    vec3 t = (across * dx.x + along * dy.x) * handedness;
    vec3 b = (across * dx.y + along * dy.y) * handedness;
    float scale = inversesqrt(max(max(dot(t, t), dot(b, b)), 1e-20));
    // Atlas rows run down the picture, the map's y up it.
    surface.normal = safeNormalize(t * scale * tangentNormal.x - b * scale * tangentNormal.y + n * tangentNormal.z, n);
    surface.occlusion = normalTexel.z;
    float smoothness = specularTexel.r;
    surface.roughness = max((1.0 - smoothness) * (1.0 - smoothness), 0.06);
    float code = specularTexel.g * 255.0;
    surface.metal = code > 229.5 ? 1.0 : 0.0;
    surface.f0 = code > 229.5 ? metalF0(code, albedo) : vec3(code / 255.0);
    // 0 is no light in the atlas (QcMaterialSynthesizer::packEmission).
    surface.emission = specularTexel.a;
    return surface;
}

// GGX highlight of a light from `l` seen from `v` on `surface`, times the cosine at the surface,
// with Schlick's Fresnel and a matching visibility term.
vec3 highlight(Surface surface, vec3 l, vec3 v)
{
    vec3 h = safeNormalize(l + v, surface.normal);
    float nl = max(dot(surface.normal, l), 0.0);
    float nv = max(dot(surface.normal, v), 1e-3);
    float nh = max(dot(surface.normal, h), 0.0);
    float a2 = surface.roughness * surface.roughness;
    float d = a2 / (3.14159265 * pow(nh * nh * (a2 - 1.0) + 1.0, 2.0));
    float k = 0.5 * surface.roughness;
    float visibility = 0.25 / ((nl * (1.0 - k) + k) * (nv * (1.0 - k) + k));
    vec3 fresnel = surface.f0 + (1.0 - surface.f0) * pow(clamp(1.0 - dot(h, v), 0.0, 1.0), 5.0);
    return min(d * visibility, 12.0) * fresnel * nl;
}

// How the relief turns a light from `l` on `surface` compared with the flat face `n`: brighter
// where it faces the light, darker where it turns away.
float relief(Surface surface, vec3 n, vec3 l)
{
    return clamp(1.0 + 1.5 * (dot(surface.normal, l) - dot(n, l)), 0.7, 1.3);
}

// The light of a surface with its material: the sky light coloured by the sun's shadow (as
// skyColour(), with the relief towards the sun), the sky's fill and the block light brighter on
// the parts of the relief that face up, the material's occlusion over all of it.
vec3 materialLight(Surface surface, vec3 n, float sunLit, vec4 parts)
{
    vec3 colour = vec3(1.0);
    float strength = shadow.toLight.w;
    if (strength > 0.0) {
        vec3 lit = shadow.litTint.rgb * sunLit * relief(surface, n, shadow.sun.xyz);
        vec3 shaded = mix(shadow.shadowTint.rgb * shadow.litTint.w, lit, min(sunLit, 1.0));
        colour = mix(vec3(1.0), max(shaded, lit), strength);
    }
    float fill = clamp(1.0 + 0.5 * (surface.normal.y - n.y), 0.8, 1.2);
    vec3 sky = max(parts.y * colour * fill, vec3(parts.z));
    return parts.x * surface.occlusion * max(sky, parts.w * fill * warmLight);
}

// The highlights and reflections of `surface`: the sun's or moon's highlight where it is lit, the
// sky in the surface's reflection (its horizon colour, as much as the sky reaches the surface),
// the block light's reflection on metals in the dark, and with lightHighlights the moving lights'.
vec3 materialShine(Surface surface, vec3 p, float sunLit, vec4 parts, int movingCount)
{
    vec3 v = safeNormalize(-p, surface.normal);
    vec3 shine = vec3(0.0);
    if (shadow.toLight.w > 0.0)
        shine += highlight(surface, shadow.sun.xyz, v) * shadow.litTint.rgb * shadow.toLight.w * sunLit;
    float nv = max(dot(surface.normal, v), 0.0);
    float smoothness = 1.0 - sqrt(surface.roughness);
    vec3 grazing = max(vec3(smoothness), surface.f0);
    vec3 fresnel = surface.f0 + (grazing - surface.f0) * pow(clamp(1.0 - nv, 0.0, 1.0), 5.0);
    // The sky's light around the surface: its horizon colour lifted towards white (the sun-lit
    // world around reflects too), as much as the sky reaches the surface; block light in the dark.
    vec3 environment = max((0.5 * frame.fogColor.rgb + 0.5) * parts.y, warmLight * parts.w * 0.6) * surface.occlusion;
    shine += fresnel * environment * smoothness * smoothness;
    if (shadow.material.y > 0.5) {
        for (int i = 0; i < 16; ++i) {
            if (i >= movingCount)
                break;
            vec4 light = frame.lights[i];
            float colour = floor(light.w / 16.0);
            float level = light.w - 16.0 * colour;
            vec3 toLight = light.xyz - p;
            float brightness = clamp((level - length(toLight)) / 15.0, 0.0, 1.0);
            shine += highlight(surface, safeNormalize(toLight, surface.normal), v) * brightness * (colour > 0.5 ? glowLight : warmLight);
        }
    }
    return shine * shadow.material.w;
}

// The share of the sun's light reaching `p` on a face `n`: facing it and outside the shadow.
float sunLight(vec3 p, vec3 n, float distance)
{
    if (shadow.toLight.w <= 0.0)
        return 0.0;
    float facing = dot(n, n) > 0.5 ? smoothstep(0.0, 0.1, dot(n, shadow.sun.xyz)) : 1.0;
    return facing > 0.0 ? facing * sunVisibility(p, n, distance) : 0.0;
}
#endif

void main()
{
    // Derivatives before any branch that depends on the pixel. The next frame of a blended face is
    // the same picture moved by whole cells, so it has the derivatives of vTexCoord.
    vec2 dx = dFdx(vTexCoord);
    vec2 dy = dFdy(vTexCoord);
    vec3 stepX = dFdx(vPosition);
    vec3 stepY = dFdy(vPosition);
    float worldStep = sqrt(max(dot(stepX, stepX), dot(stepY, stepY)));
    vec4 texel = sampleAtlas(vTexCoord, dx, dy, worldStep, vCutout);
    if (vBlend > 0.0)
        texel = mix(texel, sampleAtlas(vNextTexCoord, dx, dy, worldStep, vCutout), vBlend);
#ifndef QC_SOLID
    if (texel.a < 0.1)
        discard;
#endif
    vec3 light = vLight;
    int movingCount = int(frame.animation.z + 0.5);
#ifdef QC_SHADOWS
    // With the material maps (decision E-908; faces with a normal, not crossed plants): relief,
    // occlusion, highlights, reflections and light of its own. The shadow map is read first.
    bool material = shadow.material.x > 0.5 && dot(vNormal, vNormal) > 0.5;
    Surface surface;
    float sunLit = 0.0;
    if (material) {
        sunLit = sunLight(vPosition, vNormal, vDistance);
        surface = surfaceAt(vTexCoord, dx, dy, stepX, stepY, vNormal, texel.rgb);
        light = materialLight(surface, vNormal, sunLit, vLightParts);
    } else if (shadow.toLight.w > 0.0) {
        // Without shadows (no light above the horizon, overcast) the light of the vertex as without them.
        light = shadowedLight(vLightParts, skyColour(vPosition, vNormal, vDistance));
    }
#endif
    // Torches in hands and fireflies (realistic mode only): the surface's normal from the
    // derivatives of its position, turned towards the camera (every drawn face is seen from its
    // front; crossed planes from either side).
    vec3 across = cross(stepX, stepY);
    if (movingCount > 0 && dot(across, across) > 1e-30) {
        vec3 n = normalize(across);
        n = dot(n, vPosition) > 0.0 ? -n : n;
#ifdef QC_SHADOWS
        if (material) {
            vec3 moving = vShade * movingLight(vPosition, n, movingCount);
            light = max(light, moving * surface.occlusion * clamp(1.0 + 1.5 * dot(surface.normal - n, safeNormalize(-vPosition, n)), 0.7, 1.3));
        } else
#endif
            light = max(light, vShade * movingLight(vPosition, n, movingCount));
    }
    vec3 lit = texel.rgb * light;
#ifdef QC_SHADOWS
    if (material) {
        // Metals keep a little of their colour as diffuse light, so they do not go black where
        // nothing bright is reflected (no reflection probes); dielectrics lose what they reflect.
        lit *= mix(vec3(1.0), vec3(0.5), surface.metal);
        lit += materialShine(surface, vPosition, sunLit, vLightParts, movingCount);
        lit += texel.rgb * surface.emission * frame.animation.y;
    }
#endif
    float fog = clamp((vDistance - frame.params.x) / max(frame.params.y - frame.params.x, 0.001), 0.0, 1.0);
#ifdef QC_OPAQUE
    // Solid blocks (block_solid.frag.qsb, no discard: the GPU rejects hidden fragments before
    // shading them, decision E-756) and cut-out blocks (block_opaque.frag.qsb), both without
    // blending: a drawn texel is opaque, whatever alpha its mip level gives it (decision E-332).
    fragColor = vec4(mix(lit, frame.fogColor.rgb, fog), 1.0);
#else
    fragColor = vec4(mix(lit, frame.fogColor.rgb, fog), texel.a);
#endif
}
