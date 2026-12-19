#pragma once

#include "block.hpp"
#include "actor/construction.hpp"
#include "actor/character.hpp"
#include "helper/block-helper.hpp"

class OxygenGenerator : public Block {
    public:

        OxygenGenerator() : Block() {

        }

        float maxOxygen = 100;
        float maxCharge = 5;
        float powerUse = 5;
        float generationSpeed = 2;
        float radius = 3;
        float oxygenGiveSpeed = 30;

        // ints
        static const int FACING_VAR = 0;

        // float
        static const int OXYGEN_VAR = 0;


        TextureID texture = {};
        BlockWidget<OxygenGenerator>* widget = {};

        virtual BlockStorage onPlace(Construction* construction,ivec3 position,BlockPlaceInfo placeInfo) {
            BlockStorage storage;
            auto facing = BlockHelper::getFacingFromVector(placeInfo.normal);
            storage.setFloat(OXYGEN_VAR,0);
            storage.setFacing(FACING_VAR,facing);
            construction->addStepCallback(position);
            return storage;
        }

        void onLoad(Construction* construction,ivec3 position,BlockStorage& storage) {
            construction->getNetwork(0).changeMaxCharge(maxCharge);
        }

        void onStep(World* world,Construction* construction,ivec3 position,BlockStorage& storage,float dt) override {
            auto oxygen = storage.getFloat(OXYGEN_VAR);
            if(oxygen < maxOxygen && construction->getNetwork(0).tryUsePower(powerUse,dt)) {
                oxygen += generationSpeed * dt;
                oxygen = std::clamp(oxygen,0.0f,maxOxygen);
            }

            
            auto actors = world->overlapSphere(construction->transformPoint(position),radius);

            for(auto actor : actors) {
                if(oxygen > 0) {

                    float oxygenToGive = oxygenGiveSpeed * dt;

                    oxygen -= oxygenToGive;
                    oxygenToGive = actor->giveOxygen(oxygenToGive);
                    oxygen += oxygenToGive;
                }
            }
            storage.setFloat(OXYGEN_VAR,oxygen);
        }


        void onBreak(Construction* construction,ivec3 position,BlockStorage& storage) override {
            construction->getNetwork(0).changeMaxCharge(-maxCharge);
        }

        void addToMesh(Construction* construction,MeshData<ConstructionVertex>& meshData,ivec3 position,BlockStorage& storage) override {
            quat rotation = BlockHelper::getRotationFromFacing(storage.getFacing(FACING_VAR)) * glm::quat(glm::radians(vec3(90.0f,0.0f,0.0f)));
            BlockHelper::addSingleBlock(construction,meshData,position,texture,glm::identity<quat>());
        }

        void onInteract(Construction* construction,ivec3 position,BlockStorage& storage,Character& character) override {
            // auto oxygen = storage.getFloat(OXYGEN_VAR);
            // oxygen = character.giveOxygen(oxygen);
            // storage.setFloat(OXYGEN_VAR,oxygen);
        }

        void onLook(Construction* construction,ivec3 position,BlockStorage& storage,Character& character) override {

            if(widget == nullptr) return;

            auto menuObj = std::make_unique<BlockMenuObject<OxygenGenerator>>(construction->id, position, *widget);
            character.setPreview(std::move(menuObj));
        }


        string getTypeName() override {
            return "oxygen_generator";
        }
};