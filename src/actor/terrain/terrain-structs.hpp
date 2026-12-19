#pragma once

#include "terrain-vertex.hpp"
#include "voxel-data.hpp"
#include "graphics/material/lit-material.hpp"
#include "actor/particle-system-actor.hpp"

struct TerrainMaterial {
    LitMaterialData terrainTypes[8];
};

struct TerrainType {
    TerrainType() {};
    TerrainType(string name,Item* item,TextureID texture) : name(name), item(item), texture(texture) {}
    string name;
    Item* item = {};
    TextureID texture = 0;
    float dropChance = 0.2f;
    Actor* effect = nullptr;
};

struct OreSettings {
    TerrainType* type;
    int attempts;
    float chance;
    int minRadius;
    float maxRadius;
};

struct NoiseSettings {
    float scale = 0.8;
    int noiseOctaves = 3;
    float noiseGain = 0.5f;
    float noiseLacunarity = 2.0;
};

struct GenerationSettings {
    float noiseScale = 100;
    float radius = 20;
    float noiseFactor = 30;
    int noiseOctaves = 1;
    float noiseGain = 0.5f;
    float noiseLacunarity = 2.0;
    NoiseSettings variationNoise;
    float variationSharpness = 10;
    float debrisChance = 0.02f;
    float debrisSize = 0.1f;
    float debrisSizeVariance = 0.1f;
    TerrainType* stoneType = {};
    TerrainType* altStoneType = {};
    std::vector<OreSettings> oreSettings;

    

};


struct TerrainSettings {

    string name;

    GenerationSettings generationSettings;

    float gravity = 0;

    int chunkSize = 30;
    float baseCellSize = 0.5f; // cell size on the smallest size

    float LODdistance = 200;
    float LODfadeDistance = 5;
    int LODlayers = 3;
    float LODdistanceFactor = 3; // so the distance between each is a factor of 2

    Mesh<Vertex>* debrisMesh = {};
    MaterialObject* debrisMaterial = {};

};

struct TerraformResults {

    std::vector<ItemStack> items;

    void addItem(ItemStack giveStack) {
        for (auto&& stack : items)
        {
            if(stack.item == giveStack.item) {
                stack.amount += giveStack.amount;
                return;
            }
        }
        items.push_back(giveStack);
    }
};

struct TerraformSettings {
    bool changeTerrainType = false;
    int terrainTypeId;

};