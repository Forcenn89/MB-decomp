#version 450
layout(set = 0, binding = 0) uniform sampler2D sceneTexture;
layout(set=0,binding=1) uniform sampler2D directionalShadow;
layout(std140,set=0,binding=2) uniform GeometryShadows {
    mat4 worldFromClip;mat4 lightMatrix;vec4 parameters;vec4 eyePosition;vec4 startWall;
} shadows;
layout(location = 0) in vec2 texcoord;
layout(location = 1) in vec4 color;
layout(location = 2) in vec4 waterRegion;
layout(location = 3) in vec2 waterScroll;
layout(location = 4) in float isWater;
layout(location = 5) in vec3 worldNormal;
layout(location = 6) in vec3 emission;
layout(location = 7) in vec2 localXZ;
layout(location = 8) in vec4 clipXZ;
layout(location = 9) in float clipEnabled;
layout(location = 10) in vec3 shadowWorldPosition;
layout(location = 11) flat in float receivesShadow;
layout(location = 0) out vec4 outputColor;
layout(location = 1) out vec4 outputNormal;

// PCF follows the geometric receiver plane, not the interpolated lighting
// normal. At a silhouette the derivatives still belong to this triangle.
float compareShadowTexel(ivec2 pixel,vec3 receiver,vec2 slope,float tolerance){
    ivec2 size=textureSize(directionalShadow,0);
    pixel=clamp(pixel,ivec2(0),size-1);
    vec2 center=(vec2(pixel)+.5)*shadows.parameters.y;
    float depth=receiver.z+dot(slope,center-receiver.xy);
    return depth-tolerance<=texelFetch(directionalShadow,pixel,0).r?1.0:0.0;
}
float compareShadowBilinear(vec2 sampleUv,vec3 receiver,vec2 slope,float tolerance){
    vec2 texel=sampleUv/shadows.parameters.y-.5;
    ivec2 base=ivec2(floor(texel));vec2 blend=fract(texel);
    float top=mix(compareShadowTexel(base,receiver,slope,tolerance),compareShadowTexel(base+ivec2(1,0),receiver,slope,tolerance),blend.x);
    float bottom=mix(compareShadowTexel(base+ivec2(0,1),receiver,slope,tolerance),compareShadowTexel(base+ivec2(1,1),receiver,slope,tolerance),blend.x);
    return mix(top,bottom,blend.y);
}
float shadowAmount(vec3 coord,vec3 dx,vec3 dy,float tolerance){
    if(any(lessThanEqual(coord,vec3(0)))||any(greaterThanEqual(coord,vec3(1))))return 0.0;
    float determinant=dx.x*dy.y-dx.y*dy.x;
    if(abs(determinant)<1e-14)return 0.0;
    vec2 slope=vec2(dx.z*dy.y-dy.z*dx.y,dx.x*dy.z-dy.x*dx.z)/determinant;
    slope=clamp(slope,vec2(-8),vec2(8));
    float lit=0.0,total=0.0;
    for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x){
        float weight=float((2-abs(x))*(2-abs(y)));
        lit+=compareShadowBilinear(coord.xy+vec2(x,y)*shadows.parameters.y,coord,slope,tolerance)*weight;
        total+=weight;
    }
    float border=min(min(coord.x,1.0-coord.x),min(coord.y,1.0-coord.y));
    return (1.0-lit/total)*shadows.parameters.w*smoothstep(0.0,.025,border);
}
// The first wall is a known vertical rectangle at Z=0 in every original map.
// Close-contact rays against that rectangle have an exact solution. Use it
// only within a few shadow texels of the wall, where raster bias and PCF can
// otherwise leave a lit strip between the wall and the floor/back wall.
float startWallContact(vec3 receiver){
    if(shadows.startWall.w<.5)return 0.0;
    float distance=receiver.z-shadows.startWall.z;
    float band=max(.5,shadows.eyePosition.w*4.0);
    if(distance<0.0||distance>=band)return 0.0;
    // Direction to the original sun is normalize(1,1,-.5).
    vec2 hit=receiver.xy+vec2(2.0*distance);
    float edge=min(min(hit.x,shadows.startWall.x-hit.x),min(hit.y,shadows.startWall.y-hit.y));
    // Penumbra tends to zero at contact rather than blurring a full map texel
    // over the corner. Do not move the surface or change the collision mesh.
    float softness=max(.001,min(shadows.eyePosition.w,.09*distance));
    float covered=smoothstep(-softness,softness,edge);
    return covered*(1.0-smoothstep(band*.5,band,distance));
}
void main() {
    vec3 geometricNormal=cross(dFdx(shadowWorldPosition),dFdy(shadowWorldPosition));
    vec4 lightPosition=shadows.lightMatrix*vec4(shadowWorldPosition,1);
    vec3 shadowCoord=vec3(lightPosition.xy*.5+.5,lightPosition.z);
    vec3 shadowDx=dFdx(shadowCoord),shadowDy=dFdy(shadowCoord);
    // Keep unwrapped gradients: fract() at water tile boundaries must not
    // appear to the anisotropic sampler as a huge texture-coordinate jump.
    vec2 textureDx=dFdx(texcoord),textureDy=dFdy(texcoord);
    if(clipEnabled>0.5&&(localXZ.x<clipXZ.x||localXZ.x>clipXZ.y||localXZ.y<clipXZ.z||localXZ.y>clipXZ.w))discard;
    vec2 sampleUv = texcoord;
    if (isWater > 0.5) {
        sampleUv = waterRegion.zw + fract(texcoord + waterScroll) * waterRegion.xy;
        textureDx*=waterRegion.xy;textureDy*=waterRegion.xy;
    }
    vec4 sampled;
    if(isWater>.5)sampled=textureGrad(sceneTexture,sampleUv,textureDx,textureDy);
    else sampled=texture(sceneTexture,sampleUv);
    vec4 texel = sampled * color;
    if(texel.a<=0.001)discard;
    float normalLengthSquared = dot(worldNormal, worldNormal);
    float shade=0.0;
    const vec3 lightDirection=normalize(vec3(1.0,1.0,-0.5));
    if(shadows.parameters.x>.5&&receivesShadow>.5){
        vec3 receiverNormal=normalLengthSquared>0.000001?normalize(worldNormal):geometricNormal;
        if(normalLengthSquared<=0.000001&&dot(receiverNormal,shadows.eyePosition.xyz-shadowWorldPosition)<0.0)receiverNormal=-receiverNormal;
        // A model-only depth tolerance follows the map's world texel size.
        // It reduces crease acne without moving receiver UVs, and has no
        // effect on where that model casts its shadow on the level.
        float tolerance=shadows.parameters.z;
        if(normalLengthSquared>0.000001){
            float lightDepthScale=length(vec3(shadows.lightMatrix[0][2],shadows.lightMatrix[1][2],shadows.lightMatrix[2][2]));
            tolerance+=1.5*shadows.eyePosition.w*lightDepthScale;
        }
        if(dot(receiverNormal,lightDirection)>0.0)shade=shadowAmount(shadowCoord,shadowDx,shadowDy,tolerance);
        if(normalLengthSquared<=0.000001&&dot(receiverNormal,lightDirection)>0.0)
            shade=max(shade,startWallContact(shadowWorldPosition)*shadows.parameters.w);
    }
    // Interpolated model normals. Alpha zero preserves underlying normals for
    // particles/water; both render attachments use the same blend state.
    outputNormal=normalLengthSquared>0.000001?vec4(normalize(worldNormal)*.5+.5,texel.a):vec4(0);
    if (normalLengthSquared > 0.000001) {
        // XApplication::InitializeDeviceObjects sets D3D7 light direction to
        // (-1,-1,0.5) and ambient to 0xff4c4c4c. D3D direction points along
        // the rays, so the light vector toward the surface is (1,1,-0.5).
        vec3 n = worldNormal * inversesqrt(normalLengthSquared);
        // Keep ambient and material emission even in shadow. Cap direct light
        // before attenuation to preserve the unshadowed D3D7 appearance.
        float direct=min(1.0-0.2980392,max(dot(n,lightDirection),0.0));
        float brightness=0.2980392+direct*(1.0-shade);
        outputColor = vec4(clamp(texel.rgb * brightness + emission, 0.0, 1.0), texel.a);
    } else {
        // Terrain has baked vertex lighting, so use a restrained multiplier.
        outputColor = vec4(texel.rgb*(1.0-.7*shade),texel.a);
    }
}
