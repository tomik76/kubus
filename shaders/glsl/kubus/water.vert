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
layout(location = 1) out vec2 vUV;
layout(location = 2) out float vViewDepth;
layout(location = 3) out vec4 vShadowCoord;

void main() {
    float t = ubo.sunDir.w;
    vec3 pos = inPos;
    pos.y += sin(pos.x * 0.9 + t * 1.5) * 0.025 + cos(pos.z * 0.7 - t * 1.2) * 0.025;

    vec4 worldPos = pc.model * vec4(pos, 1.0);
    vec4 viewPos = ubo.view * worldPos;

    vWorldPos = worldPos.xyz;
    vUV = inUV;
    vViewDepth = -viewPos.z;
    vShadowCoord = ubo.lightViewProj * worldPos;

    gl_Position = ubo.proj * viewPos;
}
