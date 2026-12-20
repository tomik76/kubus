#version 450

layout(location = 0) in vec3 vWorldPos;
layout(location = 1) in vec3 vWorldNormal;
layout(location = 2) in vec4 vColor;
layout(location = 3) in vec2 vUV;
layout(location = 4) in float vViewDepth;
layout(location = 5) in vec4 vShadowCoord;

layout(set = 0, binding = 0) uniform SceneUBO {
    mat4 view;
    mat4 proj;
    mat4 lightViewProj;
    vec4 sunDir;
    vec4 cameraPos;
    vec4 params;
} ubo;

layout(set = 0, binding = 1) uniform sampler2D shadowMap;

layout(location = 0) out vec4 outWash;
layout(location = 1) out vec4 outNormalDepth;

float sampleShadowPCF(vec4 sc, float ndotl) {
    if (sc.w <= 0.0001) return 1.0;
    vec3 proj = sc.xyz / sc.w;
    vec2 uv = proj.xy * 0.5 + 0.5;
    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0 || proj.z < 0.0 || proj.z > 1.0) {
        return 1.0;
    }

    float bias = max(0.0028 * (1.0 - ndotl), 0.0009);
    vec2 texel = 1.0 / vec2(textureSize(shadowMap, 0));
    float shadow = 0.0;
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            float d = texture(shadowMap, uv + vec2(float(x), float(y)) * texel * 1.25).r;
            shadow += (proj.z - bias <= d) ? 1.0 : 0.0;
        }
    }
    return shadow / 9.0;
}

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float valueNoise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

void main() {
    vec3 N = normalize(vWorldNormal);
    vec3 L = normalize(ubo.sunDir.xyz);
    vec3 V = normalize(ubo.cameraPos.xyz - vWorldPos);
    if (!gl_FrontFacing) {
        N = -N;
    }

    float rawNdotL = max(dot(N, L), 0.0);
    float wrapped = clamp((dot(N, L) + 0.35) / 1.35, 0.0, 1.0);
    float shadow = sampleShadowPCF(vShadowCoord, rawNdotL);

    float matId = vColor.a;
    vec3 albedo = vColor.rgb;

    // Organic watercolor pigment unevenness in world space
    float pigment = valueNoise(vWorldPos.xz * 0.45 + vWorldPos.y * 0.65);
    albedo *= mix(0.90, 1.09, pigment);

    // Subtle woodgrain rings for timber/oak bark (matId 2)
    if (matId > 1.8 && matId < 2.2) {
        float grain = sin(vWorldPos.y * 9.0 + pigment * 5.0) * 0.05;
        albedo += vec3(grain, grain * 0.8, grain * 0.5);
    }

    // Honey pot warm rim sheen (matId 4)
    float honeyGlow = 0.0;
    if (matId > 3.8 && matId < 4.2) {
        vec3 H = normalize(L + V);
        honeyGlow = pow(max(dot(N, H), 0.0), 18.0) * 0.45;
    }

    // Combine soft pastoral sunlight and hemisphere sky bounce
    float skyFill = clamp(N.y * 0.5 + 0.5, 0.0, 1.0);
    float direct = wrapped * mix(0.28, 1.0, shadow);
    float shade = clamp(mix(0.32 + skyFill * 0.24, 1.06, direct), 0.12, 1.0);

    vec3 warmSun = vec3(1.03, 0.99, 0.91);
    vec3 coolShadow = vec3(0.76, 0.78, 0.79);
    vec3 lit = albedo * mix(coolShadow, warmSun, direct) * (0.58 + 0.52 * shade) + vec3(1.0, 0.88, 0.55) * honeyGlow;

    // Gentle glowing particles/bees (matId 7) stay bright and warm
    if (matId > 6.8 && matId < 7.2) {
        lit = albedo * 1.15;
        shade = 0.92;
    }

    outWash = vec4(clamp(lit, 0.0, 1.5), shade);
    outNormalDepth = vec4(N, max(vViewDepth, 0.01));
}
