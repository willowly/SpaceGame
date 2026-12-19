#version 450
#extension GL_EXT_nonuniform_qualifier : enable

#include "scene_data.hlsl"

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in ivec4 inTextureID;
layout(location = 3) in vec4 inOreBlend;

layout(location = 0) out vec3 outPosition;
layout(location = 1) out vec3 outNormal;
layout(location = 2) out ivec4 outTextureID;
layout(location = 3) out vec4 outOreBlend;
layout(location = 4) out vec4 outLightSpacePosition;
layout(location = 5) out vec4 outViewPosition;

#include "dither_push_constant.hlsl"

#include "shadow_maps.hlsl"

void main() {

    uint frameIndex = push.frameIndex;
    mat4 modelMatrix = push.modelMatrixBuffer.matrices[gl_InstanceIndex];

    gl_Position = sceneData[frameIndex].proj * sceneData[frameIndex].view * modelMatrix * vec4(inPosition, 1.0);
    outNormal = normalize(mat3(transpose(inverse(modelMatrix))) * inNormal);
    outPosition = inPosition;
    outViewPosition = sceneData[frameIndex].view * modelMatrix * vec4(inPosition, 1.0);
    outTextureID = inTextureID;
    outOreBlend = inOreBlend;

    outLightSpacePosition = getLightSpacePos(frameIndex,modelMatrix,inPosition);
    
}