#include "glm/glm.hpp"
#define GLM_ENABLE_EXPERIMENTAL
#include "glm/gtx/norm.hpp"

using glm::vec3;

class GravityWell {
    

    
        vec3 position = {};
        float radius = 40;
        float mass = 0;
        float minimum = 0.1f;

    public:

        GravityWell() {}
        GravityWell(vec3 position,float surfaceAcceleration,float radius) : position(position), mass(radius*radius*surfaceAcceleration),radius() {}

        vec3 getGravityVector(vec3 position) {
            vec3 delta = this->position - position;
            float distance2 = glm::length2(delta);

            float strength = mass/distance2;

            if(strength < minimum) {
                return vec3(0.0f);
            }

            return glm::normalize(delta) * strength;
        }

};