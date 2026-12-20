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

// Hand-drawn cotton-rag cream paper substrate
float paperHeight(vec2 px) {
    float tooth = vnoise(px * 0.42);
    float fine = vnoise(px * 1.15 + 17.3);
    float fiberH = vnoise(vec2(px.x * 0.055, px.y * 0.85) + 4.1);
    float fiberV = vnoise(vec2(px.x * 0.82, px.y * 0.06) + 9.7);
    return tooth * 0.45 + fine * 0.25 + fiberH * 0.15 + fiberV * 0.15;
}

// Directional organic dip-pen stroke pattern
float hatchLayer(vec2 px, float angle, float spacing, float wobbleAmt) {
    float c = cos(angle);
    float s = sin(angle);
    vec2 r = mat2(c, -s, s, c) * px;
    float wob = (vnoise(px * 0.045 + angle * 3.1) - 0.5) * wobbleAmt;
    float linePhase = sin((r.y + wob) * (6.2831853 / spacing));
    float stroke = smoothstep(0.62, 0.94, linePhase);
    // Natural ink breaks along each nib stroke
    float gap = smoothstep(0.20, 0.55, vnoise(vec2(r.x * 0.032, floor((r.y + wob) / spacing) * 1.7)));
    return stroke * gap;
}

// Delicate hand-sketched book-illustration sky & cloud arcs
vec3 samplePaperSky(vec2 uv, vec2 px, float time, vec3 paperCol, vec3 inkCol, float mode) {
    float horizon = clamp(1.0 - uv.y * 1.45, 0.0, 1.0);
    vec3 skyWash = mix(paperCol, vec3(0.69, 0.77, 0.82), smoothstep(0.10, 0.95, horizon) * 0.55);

    if (mode > 1.5 && mode < 2.5) {
        skyWash = paperCol;
    }

    // Soft drifting cloud bands outlined delicately in sepia ink
    vec2 cuv = vec2(uv.x * 3.2 + time * 0.008, uv.y * 4.5);
    float cn = fbm(cuv * vec2(1.0, 1.4) + vec2(2.3, 1.1));
    float cloudMask = smoothstep(0.56, 0.68, cn) * smoothstep(0.75, 0.20, uv.y);

    if (mode < 2.5 || mode > 3.5) {
        float cRight = fbm((cuv + vec2(0.018, 0.0)) * vec2(1.0, 1.4) + vec2(2.3, 1.1));
        float cDown  = fbm((cuv + vec2(0.0, 0.025)) * vec2(1.0, 1.4) + vec2(2.3, 1.1));
        float edge = clamp((abs(cn - cRight) + abs(cn - cDown)) * 9.0, 0.0, 1.0);
        edge *= smoothstep(0.47, 0.58, cn) * smoothstep(0.72, 0.16, uv.y);
        float pencilCloud = edge * (0.28 + 0.18 * vnoise(px * 0.08));
        skyWash = mix(skyWash, paperCol * 1.02, cloudMask * 0.65);
        skyWash = mix(skyWash, inkCol, pencilCloud * (mode > 3.5 ? 0.0 : 1.0));
    } else {
        skyWash = mix(skyWash, paperCol * 1.02, cloudMask * 0.55);
    }

    return skyWash;
}

void main() {
    vec2 res = max(pc.resolutionTime.xy, vec2(1.0));
    float time = pc.resolutionTime.z;
    float mode = pc.resolutionTime.w;
    float farPlane = max(pc.sunInfo.w, 10.0);

    vec2 px = vUV * res;
    vec2 texel = 1.0 / res;

    vec3 paperBase = vec3(0.962, 0.935, 0.875);
    vec3 inkSepia  = vec3(0.175, 0.132, 0.098);

    float pH = paperHeight(px);
    vec3 paperCol = paperBase * mix(0.945, 1.025, pH);

    // Subtle hand-drawn wobble applied to edge sampling UVs
    vec2 nibWobble = (vec2(vnoise(px * 0.032 + 1.2), vnoise(px * 0.032 + 8.7)) - 0.5) * texel * 1.85;
    vec2 suv = clamp(vUV + (mode > 3.5 ? vec2(0.0) : nibWobble), texel, 1.0 - texel);

    vec4 washC = texture(gWash, suv);
    vec4 ndC   = texture(gNormalDepth, suv);
    float depthC = ndC.w;
    bool isSky = (depthC <= 0.001);

    // Mode 4: raw lit scene comparison
    if (mode > 3.5) {
        vec3 raw = isSky ? vec3(0.62, 0.74, 0.84) : washC.rgb;
        outColor = vec4(raw, 1.0);
        return;
    }

    // Sobel edge detection on linear depth (log space) and world normals
    float edgeStep = 1.15;
    vec4 ndL = texture(gNormalDepth, clamp(suv + vec2(-texel.x * edgeStep, 0.0), texel, 1.0 - texel));
    vec4 ndR = texture(gNormalDepth, clamp(suv + vec2( texel.x * edgeStep, 0.0), texel, 1.0 - texel));
    vec4 ndU = texture(gNormalDepth, clamp(suv + vec2(0.0, -texel.y * edgeStep), texel, 1.0 - texel));
    vec4 ndD = texture(gNormalDepth, clamp(suv + vec2(0.0,  texel.y * edgeStep), texel, 1.0 - texel));

    float dL = (ndL.w <= 0.001) ? farPlane : ndL.w;
    float dR = (ndR.w <= 0.001) ? farPlane : ndR.w;
    float dU = (ndU.w <= 0.001) ? farPlane : ndU.w;
    float dD = (ndD.w <= 0.001) ? farPlane : ndD.w;
    float dM = isSky ? farPlane : depthC;

    float depthDiff = (abs(log(max(dL, 0.05)) - log(max(dR, 0.05)))
                     + abs(log(max(dU, 0.05)) - log(max(dD, 0.05)))) * 2.2;
    float skySilhouette = float(
        (ndL.w <= 0.001) != isSky ||
        (ndR.w <= 0.001) != isSky ||
        (ndU.w <= 0.001) != isSky ||
        (ndD.w <= 0.001) != isSky
    ) * 0.95;

    float normDiff = (length(ndL.xyz - ndR.xyz) + length(ndU.xyz - ndD.xyz)) * 0.55;
    if (isSky) {
        normDiff = 0.0;
    }

    float rawEdge = max(depthDiff * 1.1 + normDiff * 0.85, skySilhouette);
    float edgeMask = smoothstep(0.24, 0.62, rawEdge);

    // Distance fade so distant hills look softly sketched instead of muddy black
    float distFactor = clamp(dM / (farPlane * 0.72), 0.0, 1.0);
    float fogToPaper = smoothstep(0.32, 0.96, distFactor);
    edgeMask *= mix(1.0, 0.30, fogToPaper);

    // Slight nib pressure irregularity along strokes
    edgeMask *= mix(0.68, 1.12, vnoise(px * 0.065 + 4.4));
    edgeMask = clamp(edgeMask, 0.0, 1.0);

    vec3 result;
    if (isSky) {
        result = samplePaperSky(vUV, px, time, paperCol, inkSepia, mode);
        if (mode < 2.5) {
            result = mix(result, inkSepia, skySilhouette * 0.62);
        }
    } else {
        vec3 baseWash = washC.rgb;
        float tone = clamp(washC.a, 0.0, 1.0);

        // Watercolor pigment granulation & backrun darkening near edges
        float luma = dot(baseWash, vec3(0.299, 0.587, 0.114));
        vec3 mutedWash = mix(vec3(luma), baseWash, 0.78);
        mutedWash *= mix(0.91, 1.05, pH);
        float backrun = smoothstep(0.10, 0.45, rawEdge) * 0.14;
        mutedWash *= (1.0 - backrun);

        // Soft paper bleed: let highlights open up toward untouched cream paper
        vec3 watercolor = mix(mutedWash, paperCol, smoothstep(0.68, 0.98, tone) * 0.28);
        watercolor = mix(watercolor, paperCol, fogToPaper * 0.55);

        if (mode > 1.5 && mode < 2.5) {
            // Mode 2: monochrome sepia pen-and-ink on cream paper
            result = paperCol;
        } else {
            result = watercolor;
        }

        // Multi-tier E.H. Shepard directional cross-hatching (modes 1 and 2)
        if (mode < 2.5) {
            float h1 = hatchLayer(px, 0.72,  6.8, 3.2);  // primary diagonal '/'
            float h2 = hatchLayer(px, -0.68, 7.6, 3.0);  // cross diagonal '\'
            float h3 = hatchLayer(px, 0.08,  5.2, 2.4);  // dense near-horizontal
            float h4 = hatchLayer(px, 1.42,  4.8, 2.2);  // deepest shadow fill

            float w1 = smoothstep(0.70, 0.44, tone);
            float w2 = smoothstep(0.49, 0.28, tone);
            float w3 = smoothstep(0.30, 0.15, tone);
            float w4 = smoothstep(0.18, 0.06, tone);

            float hatch = clamp(h1 * w1 * 0.48 + h2 * w2 * 0.46 + h3 * w3 * 0.40 + h4 * w4 * 0.36, 0.0, 0.85);
            hatch *= mix(1.0, 0.25, fogToPaper);
            // Lighter paper tooth breaks ink naturally
            hatch *= mix(0.72, 1.08, 1.0 - pH * 0.6);

            result = mix(result, inkSepia, hatch * (mode > 1.5 ? 0.92 : 0.64));
            result = mix(result, inkSepia, edgeMask * (mode > 1.5 ? 0.95 : 0.86));
        }
    }

    // Feathered classic book-illustration margin vignette fading to blank parchment
    vec2 centered = (vUV - 0.5) * 2.0;
    float edgeNoise = (fbm(vUV * 5.5 + 3.2) - 0.5) * 0.18;
    float rad = length(centered * vec2(0.92, 1.02)) + edgeNoise;
    float marginFade = smoothstep(0.92, 1.34, rad);
    result = mix(result, paperCol, marginFade * 0.88);

    // Gentle golden glow on victory, soft warm blink on bee stumble
    if (pc.extra.x > 0.001) {
        result = mix(result, vec3(0.98, 0.91, 0.72), pc.extra.x * 0.18);
    }
    if (pc.extra.y > 0.001) {
        result = mix(result, vec3(0.84, 0.46, 0.30), pc.extra.y * 0.22);
    }

    outColor = vec4(clamp(result, 0.0, 1.0), 1.0);
}
