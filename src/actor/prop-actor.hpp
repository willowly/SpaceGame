#pragma once
#include "actor.hpp"
#include "graphics/basic-model.hpp"

class PropActor : public Actor {

    

    public:

        BasicModel model;

        PropActor() {
        }

        ~PropActor() noexcept = default;

        static std::unique_ptr<PropActor> makeInstance(PropActor* prototype,vec3 position = vec3(0),quat rotation = vec3(0)) {
            auto actor = makeInstanceFromPrototype<PropActor>(prototype);
            actor->position = position;
            actor->rotation = rotation;
            actor->updateLastTransform();
            return actor;
        }

        void spawn(World* world) override {
            
        }

        void step(World* world,float dt) override {
            updateLastTransform();
        }

        vec3 getVelocity() override {
            return vec3(0);
        }

        void setVelocity(vec3 velocity) override {
        }

        bool hasVelocity() override {
            return false;
        }

        vec3 getAngularVelocity() override
        {
            return vec3(0);
        }

        void setAngularVelocity(vec3 v) override
        {

        }

        void prePhysics(World* world) override {
            
        }

        void postPhysics(World* world) override {
            
        }

        void destroy(World* world) override {
            Actor::destroy(world);
        }

        void addRenderables(Vulkan* vulkan,float dt,float interpolation) override {
            RenderingSettings settings = {};
            settings.frustumCulling = true;
            settings.boundsMin = getInterpolatedPosition(interpolation) - vec3(1.0f);
            settings.boundsMax = getInterpolatedPosition(interpolation) + vec3(1.0f);
            Debug::drawCube(getInterpolatedPosition(interpolation),vec3(2.0f));
            model.addRenderables(vulkan,getInterpolatedPosition(interpolation),getInterpolatedRotation(interpolation),settings);
            Debug::drawPoint(position);

            
        }

        static std::unique_ptr<PropActor> makeDefaultPrototype()
        {
            auto ptr = new PropActor();
            return std::unique_ptr<PropActor>(ptr);
        }

        // Saving

        string getTypeName() override {
            return "prop_actor";
        }

        string getActorDataType() override
        {
            return getTypeName();
        }



    

        





};