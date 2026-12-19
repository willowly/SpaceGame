#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>

#include <optional>
#include <iostream>
#include "helper/math-helper.hpp"

#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Collision/ContactListener.h>
#include <Jolt/Physics/Body/BodyFilter.h>

#include "ray.hpp"

class Actor;

using glm::vec3,std::optional,MathHelper::sign;

struct SimpleRaycastHit {
    vec3 point = {};
    vec3 normal = {};
    float distance;
    SimpleRaycastHit(vec3 point,vec3 normal,float distance) : point(point),normal(normal),distance(distance) { }
};

class RaycastSettings {
    std::unique_ptr<JPH::BodyFilter> bodyFilter;

    public:
        RaycastSettings() {
            bodyFilter = std::make_unique<JPH::BodyFilter>();
        }

        void setIgnoreBody(JPH::BodyID id) {
            bodyFilter = std::make_unique<JPH::IgnoreSingleBodyFilter>(id);
        }

        JPH::BodyFilter& getBodyFilter() const {
            assert(bodyFilter != nullptr);
            return *bodyFilter;
        }
};

struct Collision {
    Actor* actor;
    JPH::BodyID body;
    Actor* otherActor;
    JPH::BodyID otherBody;
    const JPH::ContactManifold &inManifold;
};