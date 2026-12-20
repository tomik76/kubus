#version 450

layout(location = 0) in vec3 vWorldPos;
layout(location = 1) in vec2 vUV;
layout(location = 2) in float vViewDepth;
layout(location = 3) in vec4 vShadowCoord;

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

void main() {
    float t = ubo.sunDir.w;
    float edge = abs(vUV.x * 2.0 - 1.0);

    // Delicate ripple lines reminiscent of Poohsticks river ink strokes
    float r1 = sin(vWorldPos.z * 2.4 + t * 1.6 + sin(vWorldPos.x * 1.4) * 1.5);
    float r2 = cos(vWorldPos.x * 3.1 - t * 1.1 + vWorldPos.z * 0.9);
    float ripple = smoothstep(0.72, 0.97, r1 * 0.6 + r2 * 0.4);
    float shoreFoam = smoothstep(0.76, 0.96, edge + sin(vWorldPos.z * 3.0) * 0.05);

    vec3 N = normalize(vec3(r1 * 0.08, 1.0, r2 * 0.08));

    // Shadow check
    float shadow = 1.0;
    if (vShadowCoord.w > 0.0001) {
        vec3 p = vShadowCoord.xyz / vShadowCoord.w;
        vec2 suv = p.xy * 0.5 + 0.5;
        if (suv.x >= 0.0 && suv.x <= 1.0 && suv.y >= 0.0 && suv.y <= 1.0) {
            float d = texture(shadowMap, suv).r;
            shadow = (p.z - 0.003 <= d) ? 1.0 : 0.42;
        }
    }

    vec3 deepWater = vec3(0.49, 0.62, 0.67);
    vec3 shallowWash = vec3(0.67, 0.77, 0.78);
    vec3 creamHighlight = vec3(0.95, 0.92, 0.85);

    vec3 color = mix(deepWater, shallowWash, edge * 0.85);
    color = mix(color, creamHighlight, clamp(ripple * 0.48 + shoreFoam * 0.62, 0.0, 1.0));
    color *= mix(0.72, 1.02, shadow);

    float shade = clamp(mix(0.42, 0.92, shadow) + ripple * 0.08 + shoreFoam * 0.12, 0.18, 1.0);
    outWash = vec4(color, shade);
    outNormalDepth = vec4(N, max(vViewDepth, 0.01));
}
