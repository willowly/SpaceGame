#version 450


#include "scene_data.hlsl"

layout(location = 0) in vec3 normal;
layout(location = 1) in vec2 texCoord;
layout(location = 2) in vec4 lightSpacePosition;
layout(location = 3) in vec4 viewPosition;

#include "lit_material_data.hlsl"

#include "dither_push_constant.hlsl"

#include "dither_fade.hlsl"

#include "color_helper.hlsl"

#include "shading.hlsl"

void main() {

    if(!distanceDither(vec3(viewPosition),push.ditherFadeDistances.x,push.ditherFadeDistances.y)) {
        discard;
    }

    if(distanceDither(vec3(viewPosition),push.ditherFadeDistances.z,push.ditherFadeDistances.w)) {
        discard;
    }


}