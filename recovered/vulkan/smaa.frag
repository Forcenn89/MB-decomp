#version 450
#extension GL_GOOGLE_include_directive : require
layout(set=0,binding=0) uniform sampler2D colorImage;
layout(set=0,binding=1) uniform sampler2D edgesImage;
layout(set=0,binding=2) uniform sampler2D weightsImage;
layout(set=0,binding=3) uniform sampler2D areaImage;
layout(set=0,binding=4) uniform sampler2D searchImage;
layout(push_constant) uniform Parameters { vec4 metrics; int stage; } params;
layout(location=0) in vec2 uv;
layout(location=0) out vec4 outColor;
#define SMAA_GLSL_4 1
#define SMAA_PRESET_HIGH 1
#define SMAA_RT_METRICS params.metrics
#include "third_party/smaa/SMAA.hlsl"
void main(){
 if(params.stage==0){vec4 offsets[3];SMAAEdgeDetectionVS(uv,offsets);
    outColor=vec4(SMAALumaEdgeDetectionPS(uv,offsets,colorImage),0,0);}
 else if(params.stage==1){vec2 pixel;vec4 offsets[3];SMAABlendingWeightCalculationVS(uv,pixel,offsets);
    outColor=SMAABlendingWeightCalculationPS(uv,pixel,offsets,edgesImage,areaImage,searchImage,vec4(0));}
 else{vec4 offset;SMAANeighborhoodBlendingVS(uv,offset);
    outColor=SMAANeighborhoodBlendingPS(uv,offset,colorImage,weightsImage);}
}
