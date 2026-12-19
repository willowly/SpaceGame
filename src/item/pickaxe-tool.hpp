#include "tool.hpp"
#include "actor/terrain.hpp"
#include "helper/anim.hpp"
#include "actor/particle-system-actor.hpp"

#include "audio/audio-engine.hpp"
#include "math.h"
#pragma once


class PickaxeTool : public Tool {

    public:

        PickaxeTool() {

        }

        enum State {
            NEUTRAL,
            ANTICIPATION,
            COOLDOWN
        };

        enum ActionEvent {
            MINE = 0,

        };

        quat anticipationRotation = glm::quat(vec3(0,0,glm::radians(50.0f)));
        float anticipationTime = 0.3f;
        quat cooldownRotation = glm::quat(vec3(0,0,glm::radians(-50.0f)));
        float cooldownTime = 0.5;

        float mineRadius = 0.75;
        float mineAmount = 0.5;

        float reach = 5;

        int durability = 10;

        const int DAMAGE_VAR = 0;

        AudioEvent* sfx_swing = {};
        AudioEvent* sfx_dig = {};

        ParticleEffectActor* breakEffect = {};

        void pickaxe(World* world,Character& user,ItemStack& stack,Ray ray) {
            
            int damage = stack.storage.getInt(DAMAGE_VAR,0);
            auto hitOpt = world->raycast(ray,reach,LayerMask::excludes({Layers::PLAYER,Layers::ITEM}));

            world->playAudioEvent(sfx_swing);

            if(hitOpt) {
                auto hit = hitOpt.value();
                Construction* construction = dynamic_cast<Construction*>(hit.actor);
                if(construction != nullptr) {
                    vec3 placePointWorld = hit.point - hit.normal * 0.5f;
                    vec3 placePointLocal = construction->inverseTransformPoint(placePointWorld);
                    ivec3 placePointLocalInt = glm::round(placePointLocal);
                    construction->breakBlock(world,placePointLocalInt);
                    world->playAudioEvent(sfx_dig);
                    user.shake.startShake();
                    damage++;
                }
                Terrain* terrain = dynamic_cast<Terrain*>(hit.actor);
                if(terrain != nullptr) {
                    terrain->terraformSphere(world,hit.point,mineRadius,-mineAmount);
                    
                    if(breakEffect) {
                        world->spawn(ParticleEffectActor::makeInstance(breakEffect,hit.point)); //hmm
                    }

                    world->playAudioEvent(sfx_dig);
                    user.shake.startShake();
    
                    damage++;
                }
            }
            //std::cout << "damage: " << damage << std::endl;
            stack.storage.setInt(DAMAGE_VAR,damage);
            if(damage >= durability) {
                stack.clear();
            }
        }

        virtual void equip(Character& user) {
            Tool::equip(user);
        }

        virtual ItemDisplayData getItemDisplay(ItemStack& stack) {
            float damage = static_cast<float>(stack.storage.getInt(DAMAGE_VAR,0));
            return ItemDisplayData(1-(damage/durability));
        }


        

        virtual std::pair<quat,vec3> animate(Character& user,float dt) {
            float animationTimer = user.heldItemData.animationTimer;
            auto animation = std::pair<quat,vec3>(glm::identity<quat>(),vec3());
            float normTime;
            float easedTime;
            switch ((State)user.heldItemData.action) {
                case State::NEUTRAL:
                    break;
                case State::ANTICIPATION:

                    normTime = animationTimer/anticipationTime;
                    if(normTime > 0.9f) {
                        normTime = (normTime - 0.9f) / 0.1f;
                        normTime = fmin(fmax(normTime,0.0f),1.0f);
                        easedTime = Anim::easeOutCubic(normTime);
                        animation.first = glm::slerp(anticipationRotation,cooldownRotation,easedTime);
                    } else {
                        normTime = (normTime / 0.9f);
                        normTime = fmin(fmax(normTime,0.0f),1.0f);
                        easedTime = Anim::easeInSine(normTime);
                        animation.first = glm::slerp(glm::identity<quat>(),anticipationRotation,easedTime);
                    }
                    
                    break;
                case State::COOLDOWN:
                    normTime = animationTimer/cooldownTime;
                    easedTime = Anim::easeOutSine(normTime);
                    animation.first = glm::slerp(cooldownRotation,glm::identity<quat>(),easedTime);
                    break;
            }
            return animation;
            
        }

        //returns the state if transition occurs
        std::optional<State> handleTransitions(Character& user,ItemStack& stack,float dt) {
            switch ((State)user.heldItemData.action) {
                case State::NEUTRAL:

                    if(user.heldItemData.clickHold) {
                        user.heldItemData.setAction(State::ANTICIPATION);
                        return State::ANTICIPATION;
                    }
                    break;
                case State::ANTICIPATION:
                    if(user.heldItemData.actionTimer > anticipationTime) {
                        user.heldItemData.setAction(State::COOLDOWN);
                        return State::COOLDOWN;
                    }
                    break;
                case State::COOLDOWN:
                    if(user.heldItemData.actionTimer > cooldownTime) {
                        user.heldItemData.setAction(State::NEUTRAL);
                        return State::NEUTRAL;
                    }
                    break;
            }
            return std::nullopt;
        }

        void receiveActionEvent(World* world,Character& user,ItemStack& stack,int actionEvent) override {
            switch(actionEvent) {
                case ActionEvent::MINE:
                    pickaxe(world,user,stack,user.getLookRay());
                    break;
            }
        }

        void step(World* world,Character& user,ItemStack& stack,float dt,bool client) {

            auto stateOpt = handleTransitions(user,stack,dt);
            if(stateOpt) {
                if(stateOpt.value() == State::COOLDOWN) {
                    if(!client) pickaxe(world,user,stack,user.getLookRay());
                    sendActionEvent(user,ActionEvent::MINE);
                }
            }
        }

        virtual void step(World* world,Character& user,ItemStack& stack,float dt) {

            step(world,user,stack,dt,false);
        }

        virtual void stepClient(World* world,Character& user,ItemStack& stack,float dt) {

            step(world,user,stack,dt,true);
        }

        string getTypeName() override {
            return "pickaxe_tool";
        }


};