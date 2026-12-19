#pragma once
#include <glm/glm.hpp>

using glm::vec3;

struct Ray {
    vec3 origin = {};
    vec3 direction = {};
    Ray() = default;
    Ray(vec3 origin,vec3 direction) : origin(origin), direction(direction) { }
};