#pragma once
#include "type-info.hpp"
#include "actor/actors-all.hpp"


namespace TypeInfoLoader {

    inline void loadActor(Registry& registry) {

        auto actor = registry.addTypeInfo<Actor>("actor");
        actor->addConstProperty("name",&Actor::name);
        
        auto propActor = registry.addTypeInfo<PropActor>("prop_actor");
        propActor->constructorFunction = [&]() {return PropActor::makeDefaultPrototype();};
        propActor->addConstProperty("model",&PropActor::model);
        propActor->setParent(actor);


        auto particleEffectActor = registry.addTypeInfo<ParticleEffectActor>("particle_effect_actor");
        particleEffectActor->constructorFunction = [&]() {return ParticleEffectActor::makeDefaultPrototype();};
        particleEffectActor->addConstProperty("settings",&ParticleEffectActor::settings);
        particleEffectActor->setParent(actor);


        auto character = registry.addTypeInfo<Character>("character");
        character->constructorFunction = [&]() {return Character::makeDefaultPrototype();};
        character->addConstProperty("move_speed",&Character::moveSpeed);
        character->addConstProperty("look_sensitivity",&Character::lookSensitivity);
        character->addConstProperty("height",&Character::height);
        character->addConstProperty("radius",&Character::radius);
        character->addConstProperty("ground_acceleration",&Character::groundAcceleration);
        character->addConstProperty("ground_decelleration",&Character::groundDecelleration);
        character->addConstProperty("air_acceleration",&Character::airAcceleration);
        character->addConstProperty("jump_force",&Character::jumpForce);
        character->addConstProperty("craft_speed",&Character::craftSpeed);
        character->addConstProperty("max_weight",&Character::maxWeight);
        character->addConstProperty("rotation_speed",&Character::rotationSpeed);
        character->addConstProperty("rotation_acceleration",&Character::rotationAcceleration);
        character->addConstProperty("item_drop_distance",&Character::itemDropDistance);
        character->addConstProperty("third_person_camera_offset",&Character::thirdPersonCameraOffset);
        character->addConstProperty("third_person_camera_rot",&Character::thirdPersonCameraRot);
        character->addConstProperty("input_buffer",&Character::inputBuffer);
        character->addConstProperty("coyote_time",&Character::coyoteTime);
        character->addConstProperty("camera_clear_radius",&Character::cameraClearRadius);
        character->addConstProperty("inventory_disabled",&Character::inventoryDisabled);
        character->addConstProperty("model",&Character::model);
        character->addConstProperty("material",&Character::material);
        character->addConstProperty("model_scale",&Character::modelScale);
        character->addConstProperty("selector_model",&Character::selectorModel);
        character->addConstProperty("widget",&Character::widget);
        character->addConstProperty("minimum_impact_velocity",&Character::minimumImpactVelocity);
        character->addConstProperty("maximum_impact_velocity",&Character::maximumImpactVelocity);
        character->addConstProperty("minimum_impact_damage",&Character::minimumImpactDamage);

        character->addConstProperty("sfx_footstep",&Character::sfx_footstep);
        character->addConstProperty("footstep_rate",&Character::footstepRate);
        character->addConstProperty("sfx_hurt",&Character::sfx_hurt);
        character->setParent(actor);


        auto terrainType = registry.addTypeInfo<TerrainType>("terrain_type");
        terrainType->addConstProperty("item",&TerrainType::item);
        terrainType->addConstProperty("texture",&TerrainType::texture);
        terrainType->addConstProperty("dropChance",&TerrainType::dropChance);
        terrainType->addConstProperty("effect",&TerrainType::effect);
        terrainType->addConstProperty("name",&TerrainType::name); // special field, gets auto filled
        terrainType->setFolderName("terrain/types");

        auto terrainSettings = registry.addTypeInfo<TerrainSettings>("terrain_settings");
        terrainSettings->addConstProperty("generation_settings",&TerrainSettings::generationSettings);
        terrainSettings->addConstProperty("gravity",&TerrainSettings::gravity);
        terrainSettings->addConstProperty("chunk_size",&TerrainSettings::chunkSize);
        terrainSettings->addConstProperty("base_cell_size",&TerrainSettings::baseCellSize);
        terrainSettings->addConstProperty("lod_distance",&TerrainSettings::LODdistance);
        terrainSettings->addConstProperty("lod_distance_factor",&TerrainSettings::LODdistanceFactor);
        terrainSettings->addConstProperty("debris_mesh",&TerrainSettings::debrisMesh);
        terrainSettings->addConstProperty("debris_material",&TerrainSettings::debrisMaterial);
        terrainSettings->addConstProperty("name",&TerrainSettings::name); // special field, gets auto filled
        terrainSettings->setFolderName("terrain/settings");

        auto generationSettings = registry.addTypeInfo<GenerationSettings>("generation_settings");

        generationSettings->addConstProperty("noise_scale",&GenerationSettings::noiseScale);
        generationSettings->addConstProperty("radius",&GenerationSettings::radius);
        generationSettings->addConstProperty("noise_factor",&GenerationSettings::noiseFactor);
        generationSettings->addConstProperty("noise_octaves",&GenerationSettings::noiseOctaves);
        generationSettings->addConstProperty("noise_gain",&GenerationSettings::noiseGain);
        generationSettings->addConstProperty("noise_lacunarity",&GenerationSettings::noiseLacunarity);
        generationSettings->addConstProperty("stone_type",&GenerationSettings::stoneType); 
        generationSettings->addConstProperty("ore_settings",&GenerationSettings::oreSettings); 
        generationSettings->addConstProperty("debris_chance",&GenerationSettings::debrisChance);
        generationSettings->addConstProperty("debris_size",&GenerationSettings::debrisSize);

        auto oreSettings = registry.addTypeInfo<OreSettings>("ore_settings");
        oreSettings->addConstProperty("type",&OreSettings::type);
        oreSettings->addConstProperty("attempts",&OreSettings::attempts);
        oreSettings->addConstProperty("chance",&OreSettings::chance);
        oreSettings->addConstProperty("minRadius",&OreSettings::minRadius);
        oreSettings->addConstProperty("maxRadius",&OreSettings::maxRadius);
        
       


    }

}