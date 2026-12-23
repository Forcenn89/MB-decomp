#version 450
layout(set = 0, binding = 0) uniform sampler2D sourceImage;
layout(set = 0, binding = 1) uniform sampler2D depthImage;
struct PointLight {vec4 positionRadius;vec4 color;};
layout(std140,set=0,binding=2) uniform Lights {vec4 info;PointLight lights[16];vec4 normalBasis[3];vec4 viewOrigin;} frameLights;
layout(set=0,binding=3) uniform sampler2D modelNormals;
layout(set=0,binding=4) uniform sampler2D aoImage;
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 outColor;
layout(push_constant) uniform Parameters { vec2 inverseSize; float enableFxaa; float enableAo; } params;

float luma(vec3 color) { return dot(color, vec3(0.299, 0.587, 0.114)); }

// Hemisphere sampling and edge rejection adapted from MageBrosNative's
// src/gfx/device.cpp (MIT); see third_party/MageBrosNative_AO_LICENSE.txt.
float rawDepth(vec2 p){return texture(depthImage,p).r;}
float viewDepth(float d){return 10000.0/(1000.0-990.0*d);}
vec3 viewPosition(vec2 p,float z){
    vec2 projection=vec2(2.41421356*params.inverseSize.x/params.inverseSize.y,2.41421356);
    return vec3((p*2.0-1.0)*z/projection,z);
}
float occlusionAt(vec2 p){
    float d=rawDepth(p);
    if(d>=0.99999)return 1.0;
    float z=viewDepth(d);
    vec3 P=viewPosition(p,z);
    // A silhouette is not a crevice: suppress unstable depth-derived normals.
    if(any(lessThan(p,params.inverseSize*2.0))||any(greaterThan(p,vec2(1)-params.inverseSize*2.0)))return 1.0;
    vec2 ox=vec2(params.inverseSize.x,0),oy=vec2(0,params.inverseSize.y);
    float zr=viewDepth(rawDepth(p+ox)),zl=viewDepth(rawDepth(p-ox));
    float zu=viewDepth(rawDepth(p+oy)),zd=viewDepth(rawDepth(p-oy));
    vec3 dx=abs(zr-z)<abs(z-zl)?viewPosition(p+ox,zr)-P:P-viewPosition(p-ox,zl);
    vec3 dy=abs(zu-z)<abs(z-zd)?viewPosition(p+oy,zu)-P:P-viewPosition(p-oy,zd);
    float minimumX=min(abs(zr-z),abs(z-zl));
    float minimumY=min(abs(zu-z),abs(z-zd));
    if(minimumX>2.0||minimumY>2.0)return 1.0;
    vec3 crossNormal=cross(dx,dy);
    if(dot(crossNormal,crossNormal)<1e-12)return 1.0;
    vec3 N=normalize(crossNormal);
    if(dot(N,P)>0.0)N=-N;
    vec3 T=normalize(abs(N.y)<.9?cross(N,vec3(0,1,0)):cross(N,vec3(1,0,0)));
    vec3 B=cross(N,T);
    vec2 projection=vec2(2.41421356*params.inverseSize.x/params.inverseSize.y,2.41421356);
    float occ=0.0;
    const float radius=7.0;
    // Fixed hemisphere kernel. Adjacent pixels share the same directions,
    // avoiding noisy rotation while keeping the original 24 sample pattern.
    const vec3 kernel[24]=vec3[24](
        vec3( 0.03613138, 0.00000000, 0.24770424),
        vec3(-0.04662562, 0.04271289, 0.24489812),
        vec3( 0.00728375,-0.08299468, 0.24432369),
        vec3( 0.06179399, 0.08059930, 0.24579450),
        vec3(-0.11784116,-0.02084443, 0.24911402),
        vec3( 0.11688876,-0.07435508, 0.25407433),
        vec3(-0.04120795, 0.15329164, 0.26045445),
        vec3(-0.08328495,-0.16036003, 0.26801826),
        vec3( 0.19234098, 0.07024257, 0.27651201),
        vec3(-0.21372889, 0.08822424, 0.28566110),
        vec3( 0.11033211,-0.23577349, 0.29516602),
        vec3( 0.08746732, 0.27885928, 0.30469698),
        vec3(-0.28314019,-0.16408539, 0.31388691),
        vec3( 0.35695398,-0.07847548, 0.32232175),
        vec3(-0.23414158, 0.33304260, 0.32952701),
        vec3(-0.05812658,-0.44855722, 0.33494818),
        vec3( 0.38325633, 0.32300853, 0.33792141),
        vec3(-0.55351381, 0.02288981, 0.33762698),
        vec3( 0.43291741,-0.43081111, 0.33301135),
        vec3(-0.03102362, 0.67092267, 0.32264521),
        vec3(-0.47206317,-0.56568876, 0.30443598),
        vec3( 0.79909834, 0.10751704, 0.27494568),
        vec3(-0.72260902, 0.50277324, 0.22729492),
        vec3( 0.21046616,-0.93554616, 0.13987400));
    for(int i=0;i<24;++i){
        vec3 k=kernel[i];
        vec3 S=P+N*.35+(T*k.x+B*k.y+N*k.z)*radius;
        if(S.z<10.0)continue;
        vec2 point=S.xy*projection/S.z*.5+.5;
        if(any(lessThan(point,vec2(0)))||any(greaterThan(point,vec2(1))))continue;
        // Reconstruct at the texel center actually sampled, not at the
        // continuous probe position. Mixing the two creates self-occlusion.
        point=(floor(point/params.inverseSize)+.5)*params.inverseSize;
        if(all(lessThan(abs(point-p),params.inverseSize*.75)))continue;
        float depth=rawDepth(point),sz=viewDepth(depth);
        if(depth>=.99999||sz>=S.z-(.6+.001*z))continue;
        vec3 v=viewPosition(point,sz)-P;
        float dist=length(v);
        occ+=max(dot(N,v)/max(dist,.001)-.1,0.0)*
            (1.0-smoothstep(2.8,radius,dist))*(1.0-smoothstep(2.0,4.0,abs(P.z-sz)));
    }
    return 1.0-clamp(2.5*occ/24.0,0.0,.22);
}
// Bilinear reconstruction of the half-resolution AO, rejecting samples across
// depth discontinuities. This keeps object silhouettes from spreading onto walls.
float ambientOcclusion(vec2 p){
    float d=rawDepth(p);
    if(d>=.99999)return 1.0;
    float z=viewDepth(d);
    vec2 size=vec2(textureSize(aoImage,0));
    vec2 pos=p*size-.5, base=floor(pos), f=fract(pos);
    float sum=0.0, weights=0.0;
    for(int y=0;y<2;++y)for(int x=0;x<2;++x){
        vec2 q=(clamp(base+vec2(x,y),vec2(0),size-1.0)+.5)/size;
        float qd=rawDepth(q);
        float spatial=(x==0?1.0-f.x:f.x)*(y==0?1.0-f.y:f.y);
        float compatible=qd>=.99999?0.0:1.0-smoothstep(.25,1.5,abs(viewDepth(qd)-z));
        float w=spatial*compatible;
        sum+=texture(aoImage,q).r*w;weights+=w;
    }
    return weights>.0001 ? sum/weights : 1.0;
}
// Screen-space point lights: distances are in camera-space game units.
vec3 illuminate(vec3 base){
    if(frameLights.info.y<.5)return base;
    float depth=rawDepth(uv);if(depth>=.99999)return base;
    vec3 P=viewPosition(uv,viewDepth(depth));
    vec3 normal=cross(dFdx(P),dFdy(P));
    if(dot(normal,normal)<1e-10)return base;
    vec3 N=normalize(normal);
    vec4 stored=texture(modelNormals,uv);
    if(stored.a>.01){
        vec3 worldN=stored.rgb/stored.a*2.0-1.0;
        vec3 smoothN=vec3(dot(frameLights.normalBasis[0].xyz,worldN),dot(frameLights.normalBasis[1].xyz,worldN),dot(frameLights.normalBasis[2].xyz,worldN));
        if(dot(smoothN,smoothN)>1e-8)N=normalize(smoothN);
    }
    if(stored.a<=.01&&dot(N,P)>0)N=-N;
    vec3 sum=vec3(0);
    for(int i=0;i<int(frameLights.info.x);++i){
        vec3 L=frameLights.lights[i].positionRadius.xyz-P;
        float distance=length(L),radius=frameLights.lights[i].positionRadius.w;
        float attenuation=max(0.0,1.0-distance/radius);
        float facing=clamp((dot(N,L/max(distance,.001))+.3)/1.3,0.0,1.0);
        sum+=frameLights.lights[i].color.rgb*(attenuation*attenuation*facing);
    }
    return clamp(base+base*min(sum,vec3(1.5))*.75,0.0,1.0);
}
void main() {
    if(params.enableFxaa>1.5){
        vec2 p=(floor(uv/params.inverseSize)+.5)*params.inverseSize;
        float ao=occlusionAt(p);outColor=vec4(ao,ao,ao,1.0);return;
    }
    if(params.enableFxaa<0.5){
        vec4 center=texture(sourceImage,uv);
        outColor=vec4(illuminate(center.rgb*(params.enableAo>0.5?ambientOcclusion(uv):1.0)),center.a);
        return;
    }
    vec3 nw = texture(sourceImage, uv + vec2(-1.0, -1.0) * params.inverseSize).rgb;
    vec3 ne = texture(sourceImage, uv + vec2( 1.0, -1.0) * params.inverseSize).rgb;
    vec3 sw = texture(sourceImage, uv + vec2(-1.0,  1.0) * params.inverseSize).rgb;
    vec3 se = texture(sourceImage, uv + vec2( 1.0,  1.0) * params.inverseSize).rgb;
    vec4 center = texture(sourceImage, uv);
    float lumaM = luma(center.rgb);
    float lumaMin = min(lumaM, min(min(luma(nw), luma(ne)), min(luma(sw), luma(se))));
    float lumaMax = max(lumaM, max(max(luma(nw), luma(ne)), max(luma(sw), luma(se))));
    vec2 direction = vec2(-((luma(nw) + luma(ne)) - (luma(sw) + luma(se))),
                           (luma(nw) + luma(sw)) - (luma(ne) + luma(se)));
    float reduce = max((luma(nw) + luma(ne) + luma(sw) + luma(se)) * (0.25 * 0.125), 1.0 / 128.0);
    float inverseMin = 1.0 / (min(abs(direction.x), abs(direction.y)) + reduce);
    direction = clamp(direction * inverseMin, vec2(-8.0), vec2(8.0)) * params.inverseSize;
    vec3 a = 0.5 * (texture(sourceImage, uv + direction * (1.0 / 3.0 - 0.5)).rgb +
                    texture(sourceImage, uv + direction * (2.0 / 3.0 - 0.5)).rgb);
    vec3 b = a * 0.5 + 0.25 * (texture(sourceImage, uv + direction * -0.5).rgb +
                               texture(sourceImage, uv + direction *  0.5).rgb);
    float lumaB = luma(b);
    vec3 result = (lumaB < lumaMin || lumaB > lumaMax) ? a : b;
    outColor = vec4(illuminate(result*(params.enableAo>0.5?ambientOcclusion(uv):1.0)), center.a);
}
