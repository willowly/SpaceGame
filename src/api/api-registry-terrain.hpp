#pragma once

#include <sol/sol.hpp>

#include "engine/registry.hpp"
#include "engine/debug.hpp"
#include <graphics/color.hpp>
#include "api/api-registry.hpp"

using std::string,std::variant;

namespace API {






    struct TerrainRegistry {
        TerrainRegistry(Registry& registry) : registry(registry) {}
        Registry& registry;

        TerrainSettings index(string name) {
            return registry.get<TerrainSettings>(name);
        }
    };
}