#version 450

#include "scene_data.hlsl"

layout(location = 0) in vec3 position;
layout(location = 1) in vec3 normal;
layout(location = 2) flat in ivec4 oreTextureID;
layout(location = 3) in vec4 oreBlend;
layout(location = 4) in vec4 lightSpacePosition;
layout(location = 5) in vec4 viewPosition;

layout(location = 0) out vec4 outColor;


layout(binding = 1) uniform sampler2D texSampler[];

#include "lit_material_data.hlsl"

#include "dither_push_constant.hlsl"

#include "color_helper.hlsl"

#include "shading.hlsl"

#include "dither_fade.hlsl"


vec3 getAlbedo(int textureID,vec3 absNormal) {
    float texScale = 0.3f;
    vec3 albedoX = texture(texSampler[textureID],position.yz*texScale).rgb * absNormal.x;
    vec3 albedoY = texture(texSampler[textureID],position.xz*texScale).rgb * absNormal.y;
    vec3 albedoZ = texture(texSampler[textureID],position.xy*texScale).rgb * absNormal.z;
    return ((albedoX+albedoY+albedoZ)/(absNormal.x+absNormal.y+absNormal.z));
}

void main() {

    // dither
    uint frameIndex = push.frameIndex;

    float blendSharpness = 2;

    // outColor = vec4(-viewPosition.z,0,0,1);
    // return;

    if(!distanceDither(vec3(viewPosition),push.ditherFadeDistances.x,push.ditherFadeDistances.y)) {
        discard;
    }

    if(distanceDither(vec3(viewPosition),push.ditherFadeDistances.z,push.ditherFadeDistances.w)) {
        discard;
    }


    MaterialData material = push.material;

    vec3 absNormal = pow(abs(normal),vec3(blendSharpness));

    //absNormal /= dot(absNormal,1)
    

    vec3 albedoA = getAlbedo(oreTextureID.x,absNormal) * oreBlend.x;
    vec3 albedoB = getAlbedo(oreTextureID.y,absNormal) * oreBlend.y;
    vec3 albedoC = getAlbedo(oreTextureID.z,absNormal) * oreBlend.z;

    vec3 albedo = (albedoA+albedoB+albedoC)/(oreBlend.x+oreBlend.y+oreBlend.z);

    albedo = albedo * toLinear(material.color.rgb);

    // albedo = mix(albedo,albedo*vec3(0.6,0.5,0.55),clamp(oreBlend.w,0,1));
    vec3 result = simpleLitShadow(albedo,normal,lightSpacePosition);
    outColor = vec4(result.xyz, 1.0);
    //outColor = vec4(normal,1.0);
    
    //outColor = vec4(texCoord,0,0);

}