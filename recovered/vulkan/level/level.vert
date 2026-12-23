#version 450
layout(location = 0) in vec3 position;
layout(location = 1) in vec2 texcoord;
layout(location = 2) in vec4 color;
layout(location = 3) in vec3 normal;
layout(location = 4) in vec3 emissive;
layout(push_constant) uniform Transform { mat4 viewProjection; vec4 style; vec4 waterRegion; vec4 waterScroll; vec4 shadowStyle; } transform;
layout(std140,set=0,binding=2) uniform GeometryShadows {
    mat4 worldFromClip;mat4 lightMatrix;vec4 parameters;vec4 eyePosition;vec4 startWall;
} shadows;
layout(location = 0) out vec2 outTexcoord;
layout(location = 1) out vec4 outColor;
layout(location = 2) out vec4 outWaterRegion;
layout(location = 3) out vec2 outWaterScroll;
layout(location = 4) out float outIsWater;
layout(location = 5) out vec3 outWorldNormal;
layout(location = 6) out vec3 outEmission;
layout(location = 7) out vec2 outLocalXZ;
layout(location = 8) out vec4 outClipXZ;
layout(location = 9) out float outClipEnabled;
layout(location = 10) out vec3 outShadowWorldPosition;
layout(location = 11) flat out float outReceivesShadow;
void main() {
    gl_Position = transform.viewProjection * vec4(position, 1.0);
    // Keep repeating UVs intact until fragment shading. Applying fract here
    // makes both ends of each tile identical and collapses water to one texel.
    outTexcoord = texcoord;
    outColor = vec4(mix(color.rgb, vec3(1.0), transform.style.x), color.a * transform.style.y);
    outWaterRegion = transform.waterRegion;
    outWaterScroll = transform.waterScroll.xy;
    outIsWater = transform.style.z;
    // Actor mesh positions use the same yaw/pitch/roll matrix as the CPU-side
    // model transform. Rotate their normals by that matrix too; otherwise a
    // turning character keeps the lighting from its unrotated source pose.
    if (transform.waterRegion.w > 0.5 && dot(normal, normal) > 0.000001) {
        float cy = cos(transform.waterRegion.x), sy = sin(transform.waterRegion.x);
        float cp = cos(transform.waterRegion.y), sp = sin(transform.waterRegion.y);
        float cr = cos(transform.waterRegion.z), sr = sin(transform.waterRegion.z);
        mat3 actorRotation = mat3(
            vec3(cy * cr + sy * sp * sr, cp * sr, -sy * cr + cy * sp * sr),
            vec3(-cy * sr + sy * sp * cr, cp * cr, sy * sr + cy * sp * cr),
            vec3(sy * cp, -sp, cy * cp));
        outWorldNormal = actorRotation * (normal * transform.shadowStyle.yzw);
    } else {
        outWorldNormal = normal;
    }
    outEmission = emissive;
    outLocalXZ=position.xz;outClipXZ=transform.waterScroll;outClipEnabled=transform.style.w;
    outReceivesShadow=transform.shadowStyle.x;
    outShadowWorldPosition=position;
    if(shadows.parameters.x>.5&&outReceivesShadow>.5){
        vec4 world=shadows.worldFromClip*gl_Position;
        outShadowWorldPosition=world.xyz/world.w;
    }
}
