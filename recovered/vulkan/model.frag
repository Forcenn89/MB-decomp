#version 450

layout(location = 0) in vec4 color;
layout(location = 1) in vec3 worldNormal;
layout(location = 2) in vec3 emission;
layout(location = 0) out vec4 outputColor;

void main() {
    float lengthSquared = dot(worldNormal, worldNormal);
    vec3 n = lengthSquared > 0.000001 ? worldNormal * inversesqrt(lengthSquared) : vec3(0.0, 0.0, 1.0);
    vec3 light = normalize(vec3(1.0, 1.0, -0.5));
    float brightness = min(1.0, 0.2980392 + max(dot(n, light), 0.0));
    outputColor = vec4(clamp(color.rgb * brightness + emission, 0.0, 1.0), color.a);
}
