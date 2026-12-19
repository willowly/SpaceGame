#pragma once
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>

#include "physics/ray.hpp"

using glm::vec2,glm::vec3,glm::quat;

struct Frustum {
    Ray nearFace;
    Ray farFace;
    Ray rightFace;
    Ray leftFace;
    Ray topFace;
    Ray bottomFace;
};

class Camera {

    public:
        vec3 position = vec3(0);
        quat rotation = glm::identity<quat>();
        // float pitch;
        // float yaw;
        float fov = 45.0f;
        float nearClip = 0.1f;
        float farClip = 5000.0f;
        float aspect = 1;

        void move(vec3 motion) {
            position += motion;
        }

        void rotate(vec3 rotationAmount) {
            rotation *= glm::angleAxis(glm::radians(rotationAmount.x),vec3(1,0,0));
            rotation *= glm::angleAxis(glm::radians(rotationAmount.y),vec3(0,1,0));
            rotation *= glm::angleAxis(glm::radians(rotationAmount.z),vec3(0,0,1));
        }

        vec3 direction() const {
            return rotation * vec3(0,0,-1);
        }

        void setAspect(float x,float y) {
            if(x == 0 || y == 0) return; // we will not set the aspect today (would cause an error in glm)
            this->aspect = x/y;
        }

        glm::mat4 getViewMatrix() const {
            glm::mat4 view = glm::mat4(1.0f);
            view = glm::toMat4(glm::inverse(rotation)) * view;
            view = glm::translate(view,-position);
            return view;
        }

        glm::mat4 getProjectionMatrix() const {
            return glm::perspective(glm::radians(fov), aspect, nearClip, farClip);
        }

        Frustum getFrustum() const {
            Frustum frustum;
            const float halfVSide = farClip * tanf(glm::radians(fov*0.5f));
            const float halfHSide = halfVSide * aspect;
            const glm::vec3 frontMultFar = farClip * direction();

            auto Up = rotation * glm::vec3(0,1,0);
            auto Right = rotation * glm::vec3(1,0,0);

            frustum.nearFace = { position + nearClip * direction(), direction() };
            frustum.farFace = { position + frontMultFar, -direction() };
            frustum.rightFace = { position,
                                    glm::cross(frontMultFar - Right * halfHSide, Up) };
            frustum.leftFace = { position,
                                    glm::cross(Up,frontMultFar + Right * halfHSide) };
            frustum.topFace = { position,
                                    glm::cross(Right, frontMultFar - Up * halfVSide) };
            frustum.bottomFace = { position,
                                    glm::cross(frontMultFar + Up * halfVSide, Right) };


            frustum.nearFace.direction = glm::normalize(frustum.nearFace.direction);
            frustum.farFace.direction = glm::normalize(frustum.farFace.direction);
            frustum.rightFace.direction = glm::normalize(frustum.rightFace.direction);
            frustum.leftFace.direction = glm::normalize(frustum.leftFace.direction);
            frustum.topFace.direction = glm::normalize(frustum.topFace.direction);
            frustum.bottomFace.direction = glm::normalize(frustum.bottomFace.direction);

            return frustum;
        }

};