#version 450

layout(location = 0) in vec2 vUV;

layout(set = 0, binding = 0) uniform sampler2D gWash;
layout(set = 0, binding = 1) uniform sampler2D gNormalDepth;

layout(push_constant) uniform CompositePC {
    vec4 resolutionTime; // x=w, y=h, z=time, w=shaderMode (1..4)
    vec4 sunInfo;        // xyz=sunDir, w=farPlane
    vec4 extra;          // x=victoryFade, y=stumbleFlash
} pc;

layout(location = 0) out vec4 outColor;

float hash21(vec2 p) {
    p = fract(p * vec2(234.34, 435.345));
    p += dot(p, p + 34.23);
    return fract(p.x * p.y);
}

float vnoise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float fbm(vec2 p) {
    float v = 0.0;
    float a = 0.5;
    mat2 rot = mat2(0.80, -0.60, 0.60, 0.80);
    for (int i = 0; i < 4; ++i) {
        v += a * vnoise(p);
        p = rot * p * 2.03;
        a *= 0.5;
    }
    return v;
}

// Rough antique cotton-rag book paper with fibers and subtle tooth
float paperHeight(vec2 px) {
    float tooth = vnoise(px * 0.36);
    float fine = vnoise(px * 1.18 + 17.3);
    float fiberH = vnoise(vec2(px.x * 0.045, px.y * 0.90) + 4.1);
    float fiberV = vnoise(vec2(px.x * 0.85, px.y * 0.05) + 9.7);
    float foxing = smoothstep(0.76, 0.95, fbm(px * 0.012 + 21.4)) * 0.25;
    return tooth * 0.42 + fine * 0.24 + fiberH * 0.14 + fiberV * 0.12 - foxing;
}

// Organic uneven clusters so hatching leaves airy blank paper instead of zebra stripes
float sketchPatch(vec2 px, float seed) {
    float n = fbm(px * 0.017 + vec2(seed * 3.7, seed * 7.1));
    return smoothstep(0.24, 0.74, n);
}

// Loose broken dip-pen flick strokes with hand-wobble and tapered gaps
float roughHatch(vec2 px, float angle, float spacing, float wobbleAmt, float seed) {
    float c = cos(angle);
    float s = sin(angle);
    vec2 r = mat2(c, -s, s, c) * px;

    // Combine broad wrist drift and tiny nib catch on rough paper
    float drift = (fbm(px * 0.022 + seed * 5.3) - 0.5) * wobbleAmt * 1.15;
    float jitter = (vnoise(px * 0.095 + seed * 2.9) - 0.5) * wobbleAmt * 0.55;
    float yWarped = r.y + drift + jitter;

    // Slight uneven line spacing across the stroke bundle
    float localFreq = (6.2831853 / spacing) * (0.90 + 0.22 * vnoise(px * 0.014 + seed));
    float linePhase = sin(yWarped * localFreq);
    float stroke = smoothstep(0.66, 0.96, linePhase);

    // Frequent pen lifts & short hand flicks
    float bandId = floor(yWarped / spacing);
    float flick = smoothstep(0.26, 0.62, vnoise(vec2(r.x * 0.026 + bandId * 0.73, bandId * 1.9 + seed)));
    float scratch = smoothstep(0.18, 0.58, vnoise(vec2(r.x * 0.08, yWarped * 0.12) + seed * 4.1));
    return stroke * flick * mix(0.55, 1.0, scratch) * sketchPatch(px, seed);
}

// Sample loose hand-drawn depth + normal silhouette edge strength
float sampleEdgeStrength(
    vec2 uv,
    vec2 texel,
    float stepPx,
    float farPlane,
    out bool isSky,
    out float centerDepth,
    out float skyEdge
) {
    vec4 ndC = texture(gNormalDepth, uv);
    centerDepth = ndC.w;
    isSky = (centerDepth <= 0.001);

    vec4 ndL = texture(gNormalDepth, clamp(uv + vec2(-texel.x * stepPx, 0.0), texel, 1.0 - texel));
    vec4 ndR = texture(gNormalDepth, clamp(uv + vec2( texel.x * stepPx, 0.0), texel, 1.0 - texel));
    vec4 ndU = texture(gNormalDepth, clamp(uv + vec2(0.0, -texel.y * stepPx), texel, 1.0 - texel));
    vec4 ndD = texture(gNormalDepth, clamp(uv + vec2(0.0,  texel.y * stepPx), texel, 1.0 - texel));

    float dL = (ndL.w <= 0.001) ? farPlane : ndL.w;
    float dR = (ndR.w <= 0.001) ? farPlane : ndR.w;
    float dU = (ndU.w <= 0.001) ? farPlane : ndU.w;
    float dD = (ndD.w <= 0.001) ? farPlane : ndD.w;

    float depthDiff = (abs(log(max(dL, 0.05)) - log(max(dR, 0.05)))
                     + abs(log(max(dU, 0.05)) - log(max(dD, 0.05)))) * 2.15;

    skyEdge = float(
        (ndL.w <= 0.001) != isSky ||
        (ndR.w <= 0.001) != isSky ||
        (ndU.w <= 0.001) != isSky ||
        (ndD.w <= 0.001) != isSky
    );

    float normDiff = isSky ? 0.0 : (length(ndL.xyz - ndR.xyz) + length(ndU.xyz - ndD.xyz)) * 0.62;
    return max(depthDiff * 1.05 + normDiff * 0.85, skyEdge * 0.92);
}

// Airy parchment sky with very loose broken pencil cloud loops
vec3 samplePaperSky(vec2 uv, vec2 px, float time, vec3 paperCol, vec3 inkCol, vec3 pencilCol, float mode) {
    float horizon = clamp(1.0 - uv.y * 1.55, 0.0, 1.0);
    vec3 skyWash = mix(paperCol, vec3(0.71, 0.78, 0.82), smoothstep(0.14, 0.92, horizon) * 0.46);
    if (mode > 1.5 && mode < 2.5) {
        skyWash = paperCol;
    }

    vec2 drift = (vec2(vnoise(px * 0.025 + 3.0), vnoise(px * 0.025 + 9.2)) - 0.5) * 0.045;
    vec2 cuv = vec2(uv.x * 3.1 + time * 0.006, uv.y * 4.4) + drift;
    float cn = fbm(cuv * vec2(1.0, 1.35) + vec2(2.3, 1.1));
    float cloudMask = smoothstep(0.55, 0.70, cn) * smoothstep(0.72, 0.16, uv.y);

    skyWash = mix(skyWash, paperCol * 1.02, cloudMask * 0.72);

    if (mode < 2.5) {
        float cRight = fbm((cuv + vec2(0.022, 0.0)) * vec2(1.0, 1.35) + vec2(2.3, 1.1));
        float cDown  = fbm((cuv + vec2(0.0, 0.032)) * vec2(1.0, 1.35) + vec2(2.3, 1.1));
        float edge = clamp((abs(cn - cRight) + abs(cn - cDown)) * 9.5, 0.0, 1.0);
        edge *= smoothstep(0.47, 0.60, cn) * smoothstep(0.70, 0.14, uv.y);

        // Broken pencil cloud strokes + faint diagonal shade along cloud undersides
        float lift = smoothstep(0.32, 0.74, vnoise(px * 0.055 + 1.8));
        float cloudLine = edge * lift * 0.42;
        float shadeBand = smoothstep(0.52, 0.64, cn) * smoothstep(0.68, 0.50, cDown) * roughHatch(px, 0.25, 7.5, 3.8, 12.0);

        skyWash = mix(skyWash, pencilCol, clamp(cloudLine, 0.0, 0.55));
        skyWash = mix(skyWash, inkCol, shadeBand * 0.20);
    }

    return skyWash;
}

void main() {
    // Easy art-direction knobs:
    const float wobbleStrength = 3.4;  // How shaky the dip-pen line is (in pixels)
    const float ghostStrength  = 0.44; // Strength of secondary over-sketched outline
    const float hatchStrength  = 0.72; // Overall cross-hatch darkness
    const float washBleedPx    = 5.5;  // Soft watercolor spill offset outside ink lines

    vec2 res = max(pc.resolutionTime.xy, vec2(1.0));
    float time = pc.resolutionTime.z;
    float mode = pc.resolutionTime.w;
    float farPlane = max(pc.sunInfo.w, 10.0);

    vec2 px = vUV * res;
    vec2 texel = 1.0 / res;

    // Warmer 1926 antique book paper & walnut-sepia fountain-pen ink
    vec3 paperBase = vec3(0.968, 0.936, 0.858);
    vec3 inkSepia  = vec3(0.195, 0.138, 0.088);
    vec3 pencilCol = vec3(0.365, 0.300, 0.235);

    float pH = paperHeight(px);
    vec3 paperCol = paperBase * mix(0.935, 1.03, pH);

    // Quick raw pass (mode 4)
    if (mode > 3.5) {
        vec4 ndRaw = texture(gNormalDepth, vUV);
        vec3 raw = (ndRaw.w <= 0.001) ? vec3(0.62, 0.74, 0.84) : texture(gWash, vUV).rgb;
        outColor = vec4(raw, 1.0);
        return;
    }

    // Two-frequency hand wobble for primary contour (broad wrist drift + tiny nib tremor)
    vec2 broadWobble = (vec2(fbm(px * 0.015 + 1.2), fbm(px * 0.015 + 8.7)) - 0.5) * texel * wobbleStrength;
    vec2 fineTremor  = (vec2(vnoise(px * 0.085 + 4.3), vnoise(px * 0.085 + 13.1)) - 0.5) * texel * (wobbleStrength * 0.52);
    vec2 primaryUV   = clamp(vUV + broadWobble + fineTremor, texel, 1.0 - texel);

    // Secondary loose "over-sketched" ghost line shifted slightly as if traced a second time
    vec2 ghostShift  = (vec2(fbm(px * 0.012 + 19.4), fbm(px * 0.012 + 27.8)) - 0.5) * texel * 7.2
                     + vec2(1.4, -0.9) * texel;
    vec2 ghostUV     = clamp(vUV + ghostShift, texel, 1.0 - texel);

    // Misregistered watercolor wash slightly looser than the ink outline
    vec2 washOffset  = (vec2(fbm(px * 0.011 + 3.1), fbm(px * 0.011 + 14.7)) - 0.5) * texel * washBleedPx;
    vec2 washUV      = clamp(vUV + washOffset, texel, 1.0 - texel);

    bool isSky = false;
    float depthC = 0.0;
    float skyEdge = 0.0;
    float primaryStep = mix(0.95, 2.05, vnoise(px * 0.048 + 2.1)); // Uneven nib pressure / line weight
    float rawPrimary = sampleEdgeStrength(primaryUV, texel, primaryStep, farPlane, isSky, depthC, skyEdge);

    bool ghostSky = false;
    float ghostDepth = 0.0;
    float ghostSkyEdge = 0.0;
    float rawGhost = sampleEdgeStrength(ghostUV, texel, 1.15, farPlane, ghostSky, ghostDepth, ghostSkyEdge);

    vec4 washC = texture(gWash, washUV);

    // Break up lines organically so pen lifts off paper instead of forming rigid continuous boxes
    float penLiftPrimary = smoothstep(0.14, 0.54, vnoise(px * 0.042 + 6.7));
    float penLiftGhost   = smoothstep(0.32, 0.72, vnoise(px * 0.052 + 15.2));
    float nibTooth       = mix(0.60, 1.18, vnoise(px * 0.14 + 3.9));

    float dM = isSky ? farPlane : depthC;
    float distFactor = clamp(dM / (farPlane * 0.70), 0.0, 1.0);
    float fogToPaper = smoothstep(0.28, 0.94, distFactor);

    float primaryEdge = smoothstep(0.20, 0.58, rawPrimary) * mix(0.45, 1.0, penLiftPrimary) * nibTooth;
    primaryEdge = clamp(primaryEdge * mix(1.0, 0.28, fogToPaper), 0.0, 1.0);

    float ghostEdge = smoothstep(0.24, 0.62, rawGhost) * penLiftGhost * ghostStrength;
    ghostEdge = clamp(ghostEdge * mix(1.0, 0.20, fogToPaper), 0.0, 1.0);

    vec3 result;
    if (isSky) {
        result = samplePaperSky(vUV, px, time, paperCol, inkSepia, pencilCol, mode);

        // Soft watercolor bleed spilling slightly outside foreground silhouettes onto paper sky
        if (mode < 1.5 || (mode > 2.5 && mode < 3.5)) {
            vec4 spillND = texture(gNormalDepth, washUV);
            if (spillND.w > 0.001) {
                float spillFade = 1.0 - smoothstep(farPlane * 0.30, farPlane * 0.85, spillND.w);
                result = mix(result, washC.rgb, 0.28 * spillFade);
            }
        }

        if (mode < 2.5) {
            result = mix(result, inkSepia, clamp(primaryEdge * 0.72 + ghostEdge * 0.55, 0.0, 0.85));
        }
    } else {
        float tone = clamp(washC.a, 0.0, 1.0);
        // Let sunlit surfaces open up into raw cream paper; lift ink slightly on bright spots
        float shadePress = mix(1.18, 0.62, smoothstep(0.55, 0.96, tone));
        primaryEdge = clamp(primaryEdge * shadePress, 0.0, 1.0);

        // Softly muted watercolor pigment with dried backruns & granulation
        float luma = dot(washC.rgb, vec3(0.299, 0.587, 0.114));
        vec3 mutedWash = mix(vec3(luma), washC.rgb, 0.72);
        mutedWash *= mix(0.88, 1.07, pH);
        float backrun = smoothstep(0.08, 0.44, rawPrimary) * 0.16;
        mutedWash *= (1.0 - backrun);

        vec3 watercolor = mix(mutedWash, paperCol, smoothstep(0.60, 0.96, tone) * 0.38);
        watercolor = mix(watercolor, paperCol, fogToPaper * 0.58);

        if (mode > 1.5 && mode < 2.5) {
            result = paperCol; // Mode 2: pure loose dip-pen sketch on cream paper
        } else {
            result = watercolor;
        }

        // Expressive rough Shepard cross-hatching + curly foliage/fur scribbles
        if (mode < 2.5) {
            float h1 = roughHatch(px,  0.76, 7.4, 4.6,  1.0); // loose primary '/' flicks
            float h2 = roughHatch(px, -0.62, 8.2, 4.4,  4.0); // crossing '\' flicks
            float h3 = roughHatch(px,  0.11, 6.2, 4.0,  7.0); // grassy horizontal ticks
            float h4 = roughHatch(px,  1.34, 5.6, 3.6, 11.0); // deep shadow fill

            // Loose wiggly "scrumble" pen loops for shrubs, bark, and cozy plush shadows
            vec2 curlPx = px + vec2(sin(px.y * 0.095) * 3.2, cos(px.x * 0.088) * 3.2);
            float scribble = roughHatch(curlPx, 0.38, 8.8, 5.6, 15.0);

            float w1 = smoothstep(0.72, 0.40, tone);
            float w2 = smoothstep(0.50, 0.24, tone);
            float w3 = smoothstep(0.36, 0.16, tone);
            float w4 = smoothstep(0.20, 0.05, tone);
            float wS = smoothstep(0.64, 0.22, tone) * smoothstep(0.06, 0.28, tone);

            float hatch = clamp(
                h1 * w1 * 0.50 +
                h2 * w2 * 0.46 +
                h3 * w3 * 0.40 +
                h4 * w4 * 0.38 +
                scribble * wS * 0.32,
                0.0,
                0.88
            );
            hatch *= mix(1.0, 0.22, fogToPaper);
            hatch *= mix(0.66, 1.15, 1.0 - pH * 0.65);

            result = mix(result, inkSepia, hatch * (mode > 1.5 ? 0.96 : hatchStrength));
            // Combine primary rough linework + slightly fainter secondary ghost sketch
            result = mix(result, pencilCol, ghostEdge * (mode > 1.5 ? 0.72 : 0.60));
            result = mix(result, inkSepia, primaryEdge * (mode > 1.5 ? 0.94 : 0.88));
        }
    }

    // Uneven torn/dry-brush illustration vignette fading organically into blank page margin
    vec2 centered = (vUV - 0.5) * 2.0;
    float tearNoise = (fbm(vUV * 4.8 + 3.2) - 0.5) * 0.34
                    + (vnoise(vUV * 16.0 + 7.9) - 0.5) * 0.10;
    float rad = length(centered * vec2(0.90, 1.00)) + tearNoise;
    float marginFade = smoothstep(0.84, 1.28, rad);
    result = mix(result, paperCol, marginFade * 0.93);

    // Subtle celebratory golden tint or bee-stumble blush
    if (pc.extra.x > 0.001) {
        result = mix(result, vec3(0.98, 0.91, 0.72), pc.extra.x * 0.18);
    }
    if (pc.extra.y > 0.001) {
        result = mix(result, vec3(0.84, 0.46, 0.30), pc.extra.y * 0.22);
    }

    outColor = vec4(clamp(result, 0.0, 1.0), 1.0);
}
