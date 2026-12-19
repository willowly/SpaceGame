#pragma once
#include "actor.hpp"
#include "components/particle-effect.hpp"


class ParticleEffectActor : public Actor {

    
    ParticleEffect effect;

    public:
        ParticleEffectSettings settings;
        bool destroyWhenZeroParticles = true;

        ParticleEffectActor() : effect(&settings) {
            
        }

        virtual ~ParticleEffectActor() noexcept = default;

        static std::unique_ptr<ParticleEffectActor> makeDefaultPrototype() {
            auto ptr = new ParticleEffectActor();
            return std::unique_ptr<ParticleEffectActor>(ptr);
        }

        static std::unique_ptr<ParticleEffectActor> makeInstance(ParticleEffectActor* prototype,vec3 position = vec3(0),quat rotation = glm::identity<quat>()) {
            return makeInstanceFromPrototype<ParticleEffectActor>(prototype,position,rotation);
        }

        void spawn(World* world) override {
            
            effect.spawn(getPosition(),getRotation());
            effect.gravity = world->getGravityVector(getPosition()) * settings.gravityFactor;
            
        }

        string getTypeName() override 
        {
            return "particle_effect_actor";
        }

        void addRenderables(Vulkan* vulkan,float dt,float interpolation) override {
            effect.addRenderables(vulkan,dt);
        }

        void step(World* world,float dt) override {
            effect.step(getPosition(),getRotation(),dt);
            if(effect.getParticlesAlive() == 0 && destroyWhenZeroParticles) {
                destroy(world);
            }
        }

        





};