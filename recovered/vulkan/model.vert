#version 450

layout(location = 0) in vec3 position;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec4 diffuse;
layout(location = 3) in vec3 emissive;

layout(push_constant) uniform Transform {
    mat4 projection;
    mat4 rotation;
} transform;

layout(location = 0) out vec4 color;
layout(location = 1) out vec3 worldNormal;
layout(location = 2) out vec3 emission;

void main() {
    gl_Position = transform.projection * vec4(position, 1.0);
    color = diffuse;
    worldNormal = mat3(transform.rotation) * normal;
    emission = emissive;
}
