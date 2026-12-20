#version 450

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec4 inColor;
layout(location = 3) in vec2 inUV;

layout(set = 0, binding = 0) uniform SceneUBO {
    mat4 view;
    mat4 proj;
    mat4 lightViewProj;
    vec4 sunDir;
    vec4 cameraPos;
    vec4 params;
} ubo;

layout(push_constant) uniform ObjectPC {
    mat4 model;
    vec4 tint;
} pc;

layout(location = 0) out vec3 vWorldPos;
layout(location = 1) out vec3 vWorldNormal;
layout(location = 2) out vec4 vColor;
layout(location = 3) out vec2 vUV;
layout(location = 4) out float vViewDepth;
layout(location = 5) out vec4 vShadowCoord;

void main() {
    vec3 localPos = inPos;
    float matId = inColor.a;
    float t = ubo.sunDir.w;

    // Gentle storybook breeze for foliage (1.0) and grass/reeds (8.0)
    if (matId > 0.8 && matId < 1.2) {
        float sway = sin(t * 1.4 + inPos.x * 0.7 + inPos.z * 0.5) * 0.06;
        localPos.x += sway;
    } else if (matId > 7.8 && matId < 8.2) {
        float sway = sin(t * 2.1 + inPos.x * 1.9 + inPos.z * 1.3) * 0.09 * clamp(inUV.y, 0.0, 1.0);
        localPos.x += sway;
    }

    vec4 worldPos = pc.model * vec4(localPos, 1.0);
    vec4 viewPos = ubo.view * worldPos;
    mat3 normalMat = mat3(transpose(inverse(pc.model)));

    vWorldPos = worldPos.xyz;
    vWorldNormal = normalize(normalMat * inNormal);
    vColor = vec4(inColor.rgb * pc.tint.rgb, matId);
    vUV = inUV;
    vViewDepth = -viewPos.z;
    vShadowCoord = ubo.lightViewProj * worldPos;

    gl_Position = ubo.proj * viewPos;
}
